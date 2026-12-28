#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif
#include "dreamblast_disc.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define PATH_CAPACITY 4096U

static const char *const reason_names[] = {
    "none", "gdi_unreadable", "gdi_too_large", "gdi_syntax", "track_count", "track_number",
    "track_type", "sector_size", "file_name", "track_file_unreadable", "track_file_not_regular",
    "track_file_size", "track_overlap", "disc_range", "no_boot_sector", "bad_hardware_id",
    "bad_boot_name", "bad_volume_descriptor", "bad_directory", "unsupported_record",
    "boot_file_missing", "boot_file_empty", "boot_file_too_large", "sector_read",
    "out_of_memory", "load_refused", "file_offset", "arguments", "base_lba_missing"
};
_Static_assert(sizeof(reason_names) / sizeof(reason_names[0]) == (size_t)DBDISC_BASE_LBA_MISSING + 1U,
               "every reason has exactly one name");

const char *dbdisc_reason_name(dbdisc_reason reason) {
    const unsigned index = (unsigned)reason;
    if (index >= (unsigned)(sizeof(reason_names) / sizeof(reason_names[0]))) return "unknown";
    return reason_names[index];
}

static dbdisc_status refuse(dbdisc_reason *reason, dbdisc_reason value) {
    *reason = value;
    return DBDISC_REFUSED;
}

static int is_blank(char c) { return c == ' ' || c == '\t'; }

/* Returns 1 with one field, 0 at the end of the line, -1 for a malformed quote. */
static int next_field(const char **cursor, const char *end, const char **field, size_t *length) {
    const char *p = *cursor;
    while (p < end && is_blank(*p)) ++p;
    if (p == end) { *cursor = p; return 0; }
    if (*p == '"') {
        const char *close = memchr(p + 1, '"', (size_t)(end - p - 1));
        if (close == NULL) return -1;
        *field = p + 1;
        *length = (size_t)(close - p - 1);
        p = close + 1;
        if (p < end && !is_blank(*p)) return -1;
    } else {
        const char *start = p;
        while (p < end && !is_blank(*p)) ++p;
        *field = start;
        *length = (size_t)(p - start);
    }
    *cursor = p;
    return 1;
}

/* Splits the next line off the text, dropping one carriage return. Returns 0 at the end. */
static int next_line(const char **cursor, const char *end, const char **line, const char **line_end) {
    if (*cursor >= end) return 0;
    const char *stop = memchr(*cursor, '\n', (size_t)(end - *cursor));
    const char *after = stop == NULL ? end : stop + 1;
    if (stop == NULL) stop = end;
    *line = *cursor;
    *line_end = (stop > *cursor && stop[-1] == '\r') ? stop - 1 : stop;
    *cursor = after;
    return 1;
}

static int parse_u32(const char *text, size_t length, uint32_t *out) {
    uint64_t value = 0U;
    if (length == 0U || length > 10U) return 0;
    for (size_t i = 0U; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') return 0;
        value = value * 10U + (uint64_t)(text[i] - '0');
    }
    if (value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

static int name_acceptable(const char *name, size_t length) {
    if (length == 0U || length > DBDISC_MAX_NAME) return 0;
    if ((length == 1U && name[0] == '.') || (length == 2U && name[0] == '.' && name[1] == '.')) return 0;
    for (size_t i = 0U; i < length; ++i) {
        const unsigned char c = (unsigned char)name[i];
        if (c < 0x20U || c == 0x7fU || c == '/' || c == '\\') return 0;
    }
    return 1;
}

/* Reads one numeric field, or refuses the whole text as syntax. */
static int numeric_field(const char **cursor, const char *end, uint32_t *value) {
    const char *field = NULL;
    size_t length = 0U;
    return next_field(cursor, end, &field, &length) == 1 && parse_u32(field, length, value);
}

dbdisc_status dbdisc_parse_gdi(const char *text, size_t length, dbdisc_gdi *out, dbdisc_reason *reason) {
    if (text == NULL || out == NULL || reason == NULL) return DBDISC_INVALID_ARGUMENT;
    if (length == 0U || length > DBDISC_GDI_MAX || memchr(text, 0, length) != NULL)
        return refuse(reason, DBDISC_GDI_SYNTAX);
    const char *cursor = text, *end = text + length, *line, *line_end;
    if (!next_line(&cursor, end, &line, &line_end)) return refuse(reason, DBDISC_GDI_SYNTAX);
    uint32_t count = 0U;
    if (!numeric_field(&line, line_end, &count)) return refuse(reason, DBDISC_GDI_SYNTAX);
    const char *extra = NULL;
    size_t extra_length = 0U;
    if (next_field(&line, line_end, &extra, &extra_length) != 0) return refuse(reason, DBDISC_GDI_SYNTAX);
    if (count == 0U || count > DBDISC_MAX_TRACKS) return refuse(reason, DBDISC_TRACK_COUNT);

    dbdisc_gdi parsed;
    memset(&parsed, 0, sizeof(parsed));
    parsed.count = count;
    for (uint32_t i = 0U; i < count; ++i) {
        dbdisc_gdi_track *track = &parsed.track[i];
        const char *name = NULL;
        size_t name_length = 0U;
        if (!next_line(&cursor, end, &line, &line_end)) return refuse(reason, DBDISC_GDI_SYNTAX);
        if (!numeric_field(&line, line_end, &track->number) ||
            !numeric_field(&line, line_end, &track->start_lba) ||
            !numeric_field(&line, line_end, &track->type) ||
            !numeric_field(&line, line_end, &track->sector_size) ||
            next_field(&line, line_end, &name, &name_length) != 1 ||
            !numeric_field(&line, line_end, &track->file_offset) ||
            next_field(&line, line_end, &extra, &extra_length) != 0)
            return refuse(reason, DBDISC_GDI_SYNTAX);
        if (track->number != i + 1U) return refuse(reason, DBDISC_TRACK_NUMBER);
        if (track->type != 0U && track->type != 4U) return refuse(reason, DBDISC_TRACK_TYPE);
        if ((track->sector_size != 2048U && track->sector_size != 2352U) ||
            (track->type == 0U && track->sector_size != 2352U))
            return refuse(reason, DBDISC_SECTOR_SIZE);
        if (!name_acceptable(name, name_length)) return refuse(reason, DBDISC_FILE_NAME);
        /* Retail GDIs carry 0; a non-zero offset is refused until a disc needs it and a test exercises it. */
        if (track->file_offset != 0U) return refuse(reason, DBDISC_FILE_OFFSET);
        if (i > 0U && track->start_lba <= parsed.track[i - 1U].start_lba)
            return refuse(reason, DBDISC_TRACK_OVERLAP);
        memcpy(track->name, name, name_length);
    }
    while (next_line(&cursor, end, &line, &line_end)) {
        if (next_field(&line, line_end, &extra, &extra_length) != 0) return refuse(reason, DBDISC_GDI_SYNTAX);
    }
    *out = parsed;
    return DBDISC_OK;
}

dbdisc_status dbdisc_build_table(const dbdisc_gdi *gdi, const uint64_t *file_sizes, dbdisc_table *out,
                                 dbdisc_reason *reason) {
    if (gdi == NULL || file_sizes == NULL || out == NULL || reason == NULL ||
        gdi->count == 0U || gdi->count > DBDISC_MAX_TRACKS)
        return DBDISC_INVALID_ARGUMENT;
    dbdisc_table table;
    memset(&table, 0, sizeof(table));
    table.count = gdi->count;
    uint32_t covered = 0U;
    for (uint32_t i = 0U; i < gdi->count; ++i) {
        const dbdisc_gdi_track *from = &gdi->track[i];
        dbdisc_track *to = &table.track[i];
        const uint64_t size = file_sizes[i];
        if ((uint64_t)from->file_offset >= size) return refuse(reason, DBDISC_TRACK_FILE_SIZE);
        const uint64_t payload = size - (uint64_t)from->file_offset;
        if (payload % (uint64_t)from->sector_size != 0U) return refuse(reason, DBDISC_TRACK_FILE_SIZE);
        const uint64_t sectors = payload / (uint64_t)from->sector_size;
        if ((uint64_t)from->start_lba > (uint64_t)DBDISC_MAX_LBA ||
            sectors > (uint64_t)DBDISC_MAX_LBA - (uint64_t)from->start_lba)
            return refuse(reason, DBDISC_DISC_RANGE);
        to->number = from->number;
        to->start_lba = from->start_lba;
        to->sector_count = (uint32_t)sectors;
        to->type = from->type;
        to->sector_size = from->sector_size;
        to->file_offset = from->file_offset;
        if (i > 0U && (uint64_t)table.track[i - 1U].start_lba + (uint64_t)table.track[i - 1U].sector_count >
                          (uint64_t)from->start_lba)
            return refuse(reason, DBDISC_TRACK_OVERLAP);
        if (from->start_lba > covered) {
            table.gaps[table.gap_count].start_lba = covered;
            table.gaps[table.gap_count].sector_count = from->start_lba - covered;
            ++table.gap_count;
        }
        covered = from->start_lba + to->sector_count;
    }
    *out = table;
    return DBDISC_OK;
}

static void close_all(int *fds, uint32_t count) {
    for (uint32_t i = 0U; i < count; ++i) {
        if (fds[i] >= 0) (void)close(fds[i]);
        fds[i] = -1;
    }
}

static int read_all(int fd, uint8_t *buffer, size_t length, uint64_t offset) {
    size_t done = 0U;
    while (done < length) {
        const ssize_t got = pread(fd, buffer + done, length - done, (off_t)(offset + done));
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return 0;
        done += (size_t)got;
    }
    return 1;
}

dbdisc_status dbdisc_open(const char *path, dbdisc_image *image, dbdisc_reason *reason) {
    if (path == NULL || image == NULL || reason == NULL) return DBDISC_INVALID_ARGUMENT;
    const size_t path_length = strlen(path);
    const char *slash = strrchr(path, '/');
    const char *base = slash == NULL ? path : slash + 1;
    if (path_length == 0U || path_length >= PATH_CAPACITY || *base == '\0')
        return refuse(reason, DBDISC_GDI_UNREADABLE);
    char directory[PATH_CAPACITY];
    if (slash == NULL) {
        directory[0] = '.';
        directory[1] = '\0';
    } else {
        const size_t prefix = slash == path ? 1U : (size_t)(slash - path);
        memcpy(directory, path, prefix);
        directory[prefix] = '\0';
    }
    /* One directory handle serves the .gdi and every track file, so a path swap cannot split them. */
    const int directory_fd = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (directory_fd < 0) return refuse(reason, DBDISC_GDI_UNREADABLE);
    const int gdi_fd = openat(directory_fd, base, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (gdi_fd < 0) {
        (void)close(directory_fd);
        return refuse(reason, DBDISC_GDI_UNREADABLE);
    }
    struct stat info;
    if (fstat(gdi_fd, &info) != 0 || !S_ISREG(info.st_mode)) {
        (void)close(gdi_fd);
        (void)close(directory_fd);
        return refuse(reason, DBDISC_GDI_UNREADABLE);
    }
    if (info.st_size < 0 || (uintmax_t)info.st_size > (uintmax_t)DBDISC_GDI_MAX) {
        (void)close(gdi_fd);
        (void)close(directory_fd);
        return refuse(reason, DBDISC_GDI_TOO_LARGE);
    }
    char text[DBDISC_GDI_MAX];
    const int read_ok = read_all(gdi_fd, (uint8_t *)text, (size_t)info.st_size, 0U);
    (void)close(gdi_fd);
    if (!read_ok) {
        (void)close(directory_fd);
        return refuse(reason, DBDISC_GDI_UNREADABLE);
    }
    dbdisc_gdi gdi;
    const dbdisc_status parsed = dbdisc_parse_gdi(text, (size_t)info.st_size, &gdi, reason);
    if (parsed != DBDISC_OK) {
        (void)close(directory_fd);
        return parsed;
    }
    int fds[DBDISC_MAX_TRACKS];
    uint64_t sizes[DBDISC_MAX_TRACKS];
    for (uint32_t i = 0U; i < DBDISC_MAX_TRACKS; ++i) fds[i] = -1;
    for (uint32_t i = 0U; i < gdi.count; ++i) {
        fds[i] = openat(directory_fd, gdi.track[i].name, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
        struct stat track_info;
        dbdisc_reason failure = DBDISC_NONE;
        if (fds[i] < 0) failure = DBDISC_TRACK_FILE_UNREADABLE;
        else if (fstat(fds[i], &track_info) != 0) failure = DBDISC_TRACK_FILE_UNREADABLE;
        else if (!S_ISREG(track_info.st_mode)) failure = DBDISC_TRACK_FILE_NOT_REGULAR;
        else if (track_info.st_size < 0) failure = DBDISC_TRACK_FILE_SIZE;
        if (failure != DBDISC_NONE) {
            close_all(fds, gdi.count);
            (void)close(directory_fd);
            return refuse(reason, failure);
        }
        sizes[i] = (uint64_t)track_info.st_size;
    }
    (void)close(directory_fd);
    dbdisc_table table;
    const dbdisc_status built = dbdisc_build_table(&gdi, sizes, &table, reason);
    if (built != DBDISC_OK) {
        close_all(fds, gdi.count);
        return built;
    }
    image->table = table;
    memcpy(image->fd, fds, sizeof(fds));
    return DBDISC_OK;
}

dbdisc_status dbdisc_open_image(const char *path, uint32_t base_lba, uint32_t sector_size,
                                dbdisc_image *image, dbdisc_reason *reason) {
    if (path == NULL || image == NULL || reason == NULL || (sector_size != 2048U && sector_size != 2352U))
        return DBDISC_INVALID_ARGUMENT;
    const int fd = path[0] == '\0' ? -1 : open(path, O_RDONLY | O_CLOEXEC | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) return refuse(reason, DBDISC_TRACK_FILE_UNREADABLE);
    struct stat info;
    dbdisc_reason failure = DBDISC_NONE;
    if (fstat(fd, &info) != 0) failure = DBDISC_TRACK_FILE_UNREADABLE;
    else if (!S_ISREG(info.st_mode)) failure = DBDISC_TRACK_FILE_NOT_REGULAR;
    else if (info.st_size < 0) failure = DBDISC_TRACK_FILE_SIZE;
    if (failure != DBDISC_NONE) {
        (void)close(fd);
        return refuse(reason, failure);
    }
    dbdisc_gdi gdi;
    memset(&gdi, 0, sizeof(gdi));
    gdi.count = 1U;
    gdi.track[0].number = 1U;
    gdi.track[0].start_lba = base_lba;
    gdi.track[0].type = 4U;
    gdi.track[0].sector_size = sector_size;
    const uint64_t size = (uint64_t)info.st_size;
    dbdisc_table table;
    const dbdisc_status built = dbdisc_build_table(&gdi, &size, &table, reason);
    if (built != DBDISC_OK) {
        (void)close(fd);
        return built;
    }
    image->table = table;
    for (uint32_t i = 0U; i < DBDISC_MAX_TRACKS; ++i) image->fd[i] = -1;
    image->fd[0] = fd;
    return DBDISC_OK;
}

void dbdisc_close(dbdisc_image *image) {
    if (image == NULL) return;
    close_all(image->fd, image->table.count);
    image->table.count = 0U;
}

const dbdisc_table *dbdisc_image_table(const dbdisc_image *image) {
    return image == NULL ? NULL : &image->table;
}

dbdisc_status dbdisc_layout(const dbdisc_image *image, db_disc_layout *out) {
    if (image == NULL || out == NULL || image->table.count == 0U || image->table.count > DB_DISC_MAX_TRACKS)
        return DBDISC_INVALID_ARGUMENT;
    memset(out, 0, sizeof(*out));
    out->track_count = image->table.count;
    for (uint32_t i = 0U; i < image->table.count; ++i) {
        const dbdisc_track *track = &image->table.track[i];
        out->tracks[i].number = track->number;
        out->tracks[i].start_lba = track->start_lba;
        out->tracks[i].sector_count = track->sector_count;
        out->tracks[i].data = track->type == 4U ? 1U : 0U;
    }
    return DBDISC_OK;
}

db_sector_status dbdisc_read_sector(void *context, uint32_t lba, db_sector_form form, uint8_t *out,
                                    size_t capacity) {
    const dbdisc_image *image = context;
    if (image == NULL || out == NULL || (form != DB_SECTOR_USER_2048 && form != DB_SECTOR_RAW_2352) ||
        capacity < (form == DB_SECTOR_USER_2048 ? (size_t)DB_SECTOR_USER_BYTES : (size_t)DB_SECTOR_RAW_BYTES))
        return DB_SECTOR_INVALID_ARGUMENT;
    for (uint32_t i = 0U; i < image->table.count; ++i) {
        const dbdisc_track *track = &image->table.track[i];
        if (lba < track->start_lba || lba - track->start_lba >= track->sector_count) continue;
        if (track->type != 4U) return DB_SECTOR_NOT_DATA;
        if (form == DB_SECTOR_RAW_2352 && track->sector_size != DB_SECTOR_RAW_BYTES) return DB_SECTOR_NO_RAW;
        uint8_t sector[DB_SECTOR_RAW_BYTES];
        const uint64_t offset = (uint64_t)track->file_offset +
                                (uint64_t)(lba - track->start_lba) * (uint64_t)track->sector_size;
        if (!read_all(image->fd[i], sector, track->sector_size, offset)) return DB_SECTOR_IO_ERROR;
        if (form == DB_SECTOR_RAW_2352) {
            memcpy(out, sector, DB_SECTOR_RAW_BYTES);
        } else if (track->sector_size == DB_SECTOR_RAW_BYTES) {
            if (sector[15] != 1U) return DB_SECTOR_NOT_DATA;
            memcpy(out, sector + 16, DB_SECTOR_USER_BYTES);
        } else {
            memcpy(out, sector, DB_SECTOR_USER_BYTES);
        }
        return DB_SECTOR_OK;
    }
    return DB_SECTOR_OUT_OF_RANGE;
}
