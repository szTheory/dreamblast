/* Seeded input fuzz of the GDI, ISO9660, boot and plain-image parsers. Valid inputs are built in
 * memory (GDI text, file sizes, and a sector store holding the boot sector, volume descriptor,
 * root directory and boot file served through a db_sector_read callback). A linear congruential
 * generator with a fixed seed applies byte flips, boundary values, truncation, field
 * duplication and callback status errors. The image target serializes the store as an ISO or a
 * raw image into one reused temporary file, mutates the bytes, length, mode byte and base
 * address, then opens and boots it. No binary is committed; the temporary file is removed.
 *
 * Usage: db-disc-fuzz [FOLDER]   (the temporary file goes in FOLDER, else TMPDIR, else /tmp)
 *
 * Every case checks: the status is a declared value, a refusal names a reason other than none
 * and leaves its outputs unchanged, and an accepted table has no overlap and stays inside the
 * address bound. Each pass is run twice and the outcome hashes must be equal. */
#define _POSIX_C_SOURCE 200809L

#include "dreamblast_disc.h"

#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SEED UINT32_C(0x20202020)
#define GDI_CASES 20000U
#define ROOT_CASES 20000U
#define BOOT_CASES 200U
#define IMAGE_CASES 400U
#define GDI_LIMIT 400U

#define STORE_BASE DBDISC_BOOT_VOLUME_LBA
#define STORE_SECTORS 21U
#define PVD_INDEX 16U
#define ROOT_INDEX 17U
#define FILE_INDEX 18U
#define FILE_BYTES 3000U
#define RECORD_AT 68U
#define NAME_AT 0x60U
#define SENTINEL 0xA5U

typedef struct rng { uint32_t x; } rng;

static uint32_t next(rng *r) {
    r->x = r->x * UINT32_C(1664525) + UINT32_C(1013904223);
    return r->x >> 8;
}
static uint32_t below(rng *r, uint32_t n) { return next(r) % n; }

static const uint32_t boundary[] = {
    0U, 1U, 0x7FU, 0xFFU, 0x7FFFU, 0xFFFFU, 0x7FFFFFFFU, 0x80000000U, 0xFFFFFFFFU,
    DBDISC_MAX_LBA, DBDISC_MAX_LBA - 1U, DBDISC_MAX_LBA + 1U, 2048U, 2049U, 131072U, 131073U
};
#define BOUNDARIES ((uint32_t)(sizeof(boundary) / sizeof(boundary[0])))

static uint32_t pick_boundary(rng *r) { return boundary[below(r, BOUNDARIES)]; }

static uint64_t hash_mix(uint64_t h, uint64_t value) {
    for (unsigned i = 0U; i < 8U; ++i) {
        h ^= (value >> (8U * i)) & 0xFFU;
        h *= UINT64_C(0x100000001B3);
    }
    return h;
}
#define HASH_INIT UINT64_C(0xCBF29CE484222325)

static int failed_target;
static const char *failed_name;

#define REQUIRE(name, index, condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL seed=0x%08" PRIX32 " target=%s case=%" PRIu32 " %s:%d: %s\n", \
                      SEED, (name), (uint32_t)(index), __FILE__, __LINE__, #condition); \
        failed_target = 1; \
        failed_name = (name); \
        return 0; \
    } \
} while (0)

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void put32be(uint8_t *p, uint32_t v) {
    p[3] = (uint8_t)v; p[2] = (uint8_t)(v >> 8); p[1] = (uint8_t)(v >> 16); p[0] = (uint8_t)(v >> 24);
}

/* Applies one mutation to a flat byte buffer. */
static size_t mutate_bytes(rng *r, uint8_t *data, size_t length, size_t capacity) {
    if (length == 0U) return 0U;
    switch (below(r, 5U)) {
    case 0: data[below(r, (uint32_t)length)] ^= (uint8_t)(1U + below(r, 255U)); break;
    case 1: data[below(r, (uint32_t)length)] = (uint8_t)pick_boundary(r); break;
    case 2: length = below(r, (uint32_t)length + 1U); break;
    case 3: {
        const size_t size = 1U + below(r, 24U);
        const size_t from = below(r, (uint32_t)length), to = below(r, (uint32_t)length);
        if (from + size <= length && length + size <= capacity) {
            memmove(data + to + size, data + to, length - to);
            memmove(data + to, data + (from >= to ? from + size : from), size);
            length += size;
        }
        break;
    }
    default: {
        /* Replace a short run with the decimal text of a boundary value. */
        char digits[16];
        const int count = snprintf(digits, sizeof(digits), "%" PRIu32, pick_boundary(r));
        const size_t at = below(r, (uint32_t)length);
        for (int i = 0; i < count && at + (size_t)i < length; ++i) data[at + (size_t)i] = (uint8_t)digits[i];
        break;
    }
    }
    return length;
}

/* ---- GDI parse and table build ---- */

static const char gdi_text[] =
    "3\n1 0 4 2048 track01.bin 0\n2 450 0 2352 track02.raw 0\n3 45000 4 2048 \"track 03.bin\" 0\n";
static const uint64_t gdi_sizes[3] = { 400U * 2048U, 100U * 2352U, 21U * 2048U };

static int table_sound(const dbdisc_table *table) {
    if (table->count == 0U || table->count > DBDISC_MAX_TRACKS || table->gap_count > table->count) return 0;
    for (uint32_t i = 0U; i < table->count; ++i) {
        const dbdisc_track *t = &table->track[i];
        if ((uint64_t)t->start_lba + t->sector_count > DBDISC_MAX_LBA) return 0;
        if (i > 0U && (uint64_t)table->track[i - 1U].start_lba + table->track[i - 1U].sector_count > t->start_lba)
            return 0;
    }
    for (uint32_t i = 0U; i < table->gap_count; ++i)
        if ((uint64_t)table->gaps[i].start_lba + table->gaps[i].sector_count > DBDISC_MAX_LBA) return 0;
    return 1;
}

static int status_declared(dbdisc_status s) { return (unsigned)s <= (unsigned)DBDISC_RESOURCE_EXHAUSTED; }
static int reason_declared(dbdisc_reason r) { return (unsigned)r <= (unsigned)DBDISC_BASE_LBA_MISSING; }

static int gdi_pass(uint64_t *hash, uint32_t *accepted, uint32_t *refused) {
    rng r = { SEED };
    *hash = HASH_INIT;
    *accepted = *refused = 0U;
    static dbdisc_gdi gdi_sentinel_ref;
    static dbdisc_table table_sentinel_ref;
    memset(&gdi_sentinel_ref, SENTINEL, sizeof(gdi_sentinel_ref));
    memset(&table_sentinel_ref, SENTINEL, sizeof(table_sentinel_ref));
    for (uint32_t index = 0U; index < GDI_CASES; ++index) {
        uint8_t scratch[GDI_LIMIT];
        size_t length = sizeof(gdi_text) - 1U;
        memcpy(scratch, gdi_text, length);
        uint64_t sizes[3] = { gdi_sizes[0], gdi_sizes[1], gdi_sizes[2] };
        if (index > 0U) {
            const uint32_t ops = 1U + below(&r, 3U);
            for (uint32_t k = 0U; k < ops; ++k) {
                if (below(&r, 6U) == 0U) sizes[below(&r, 3U)] = below(&r, 2U) == 0U ? pick_boundary(&r) : (uint64_t)next(&r) * 2048U;
                else length = mutate_bytes(&r, scratch, length, sizeof(scratch));
            }
        }
        /* The parser sees an exact-size copy, so an overread is an ASan report. */
        char *text = malloc(length > 0U ? length : 1U);
        REQUIRE("gdi", index, text != NULL);
        memcpy(text, scratch, length);
        static dbdisc_gdi gdi;
        memset(&gdi, SENTINEL, sizeof(gdi));
        dbdisc_reason reason = DBDISC_NONE;
        const dbdisc_status status = dbdisc_parse_gdi(text, length, &gdi, &reason);
        free(text);
        REQUIRE("gdi", index, status_declared(status) && status != DBDISC_INVALID_ARGUMENT);
        *hash = hash_mix(*hash, (uint64_t)status);
        if (status != DBDISC_OK) {
            REQUIRE("gdi", index, reason != DBDISC_NONE && reason_declared(reason));
            REQUIRE("gdi", index, memcmp(&gdi, &gdi_sentinel_ref, sizeof(gdi)) == 0);
            *hash = hash_mix(*hash, (uint64_t)reason);
            ++*refused;
            continue;
        }
        REQUIRE("gdi", index, gdi.count > 0U && gdi.count <= DBDISC_MAX_TRACKS);
        *hash = hash_mix(*hash, gdi.count);
        uint64_t file_sizes[DBDISC_MAX_TRACKS];
        for (uint32_t i = 0U; i < DBDISC_MAX_TRACKS; ++i) file_sizes[i] = i < 3U ? sizes[i] : sizes[i % 3U];
        static dbdisc_table table;
        memset(&table, SENTINEL, sizeof(table));
        reason = DBDISC_NONE;
        const dbdisc_status built = dbdisc_build_table(&gdi, file_sizes, &table, &reason);
        REQUIRE("gdi", index, status_declared(built) && built != DBDISC_INVALID_ARGUMENT);
        *hash = hash_mix(*hash, (uint64_t)built);
        if (built != DBDISC_OK) {
            REQUIRE("gdi", index, reason != DBDISC_NONE && reason_declared(reason));
            REQUIRE("gdi", index, memcmp(&table, &table_sentinel_ref, sizeof(table)) == 0);
            *hash = hash_mix(*hash, (uint64_t)reason);
            ++*refused;
            continue;
        }
        REQUIRE("gdi", index, table_sound(&table));
        for (uint32_t i = 0U; i < table.count; ++i) {
            *hash = hash_mix(*hash, table.track[i].start_lba);
            *hash = hash_mix(*hash, table.track[i].sector_count);
        }
        ++*accepted;
    }
    return 1;
}

/* ---- sector store ---- */

typedef struct store {
    uint8_t sector[STORE_SECTORS][DB_SECTOR_USER_BYTES];
    uint32_t fail_lba;
    db_sector_status fail_status;
} store;

static void store_build(store *s) {
    memset(s, 0, sizeof(*s));
    s->fail_lba = UINT32_MAX;
    s->fail_status = DB_SECTOR_OK;
    uint8_t *boot = s->sector[0];
    memcpy(boot, "SEGA SEGAKATANA ", 16U);
    memset(boot + NAME_AT, ' ', 16U);
    memcpy(boot + NAME_AT, "BOOT.BIN", 8U);
    uint8_t *pvd = s->sector[PVD_INDEX];
    pvd[0] = 1U;
    memcpy(pvd + 1, "CD001", 5U);
    pvd[6] = 1U;
    pvd[128] = 0x00U;
    pvd[129] = 0x08U;
    pvd[156] = 34U;
    put32(pvd + 158, STORE_BASE + ROOT_INDEX);
    put32be(pvd + 162, STORE_BASE + ROOT_INDEX);
    put32(pvd + 166, DB_SECTOR_USER_BYTES);
    put32be(pvd + 170, DB_SECTOR_USER_BYTES);
    uint8_t *root = s->sector[ROOT_INDEX];
    root[0] = 34U; root[25] = 0x02U; root[32] = 1U;
    root[34] = 34U; root[34 + 25] = 0x02U; root[34 + 32] = 1U; root[34 + 33] = 1U;
    uint8_t *file = root + RECORD_AT;
    file[0] = 44U;
    put32(file + 2, STORE_BASE + FILE_INDEX);
    put32be(file + 6, STORE_BASE + FILE_INDEX);
    put32(file + 10, FILE_BYTES);
    put32be(file + 14, FILE_BYTES);
    file[32] = 10U;
    memcpy(file + 33, "BOOT.BIN;1", 10U);
    for (uint32_t i = 0U; i < FILE_BYTES; ++i) s->sector[FILE_INDEX][i % DB_SECTOR_USER_BYTES] ^= (uint8_t)(i * 7U);
    for (uint32_t i = 0U; i < 952U; ++i) s->sector[FILE_INDEX + 1U][i] = (uint8_t)(i * 5U + 1U);
}

static db_sector_status store_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out,
                                   size_t capacity) {
    const store *s = context;
    if (form != DB_SECTOR_USER_2048 || capacity < DB_SECTOR_USER_BYTES) return DB_SECTOR_INVALID_ARGUMENT;
    if (lba == s->fail_lba && s->fail_status != DB_SECTOR_OK) return s->fail_status;
    if (lba < STORE_BASE || lba - STORE_BASE >= STORE_SECTORS) return DB_SECTOR_OUT_OF_RANGE;
    memcpy(out, s->sector[lba - STORE_BASE], DB_SECTOR_USER_BYTES);
    return DB_SECTOR_OK;
}

/* Interesting byte positions: where each parser looks. */
static const struct { uint32_t index, offset; } field[] = {
    { 0U, 0U }, { 0U, 15U }, { 0U, NAME_AT }, { 0U, NAME_AT + 7U }, { 0U, NAME_AT + 15U },
    { PVD_INDEX, 0U }, { PVD_INDEX, 1U }, { PVD_INDEX, 6U }, { PVD_INDEX, 128U }, { PVD_INDEX, 129U },
    { PVD_INDEX, 156U }, { PVD_INDEX, 158U }, { PVD_INDEX, 166U },
    { ROOT_INDEX, 0U }, { ROOT_INDEX, 25U }, { ROOT_INDEX, 32U }, { ROOT_INDEX, 34U },
    { ROOT_INDEX, RECORD_AT }, { ROOT_INDEX, RECORD_AT + 2U }, { ROOT_INDEX, RECORD_AT + 10U },
    { ROOT_INDEX, RECORD_AT + 25U }, { ROOT_INDEX, RECORD_AT + 26U }, { ROOT_INDEX, RECORD_AT + 27U },
    { ROOT_INDEX, RECORD_AT + 32U }, { ROOT_INDEX, RECORD_AT + 33U }
};
#define FIELDS ((uint32_t)(sizeof(field) / sizeof(field[0])))

static void store_mutate(rng *r, store *s) {
    const uint32_t ops = 1U + below(r, 3U);
    for (uint32_t k = 0U; k < ops; ++k) {
        const uint32_t kind = below(r, 6U);
        const uint32_t f = below(r, FIELDS);
        const uint32_t index = field[f].index;
        uint8_t *sector = s->sector[index];
        switch (kind) {
        case 0: sector[field[f].offset] ^= (uint8_t)(1U + below(r, 255U)); break;
        case 1: sector[field[f].offset] = (uint8_t)pick_boundary(r); break;
        case 2: {
            const uint32_t at = field[f].offset;
            if (at + 4U <= DB_SECTOR_USER_BYTES) put32(sector + at, pick_boundary(r));
            break;
        }
        case 3: {
            /* Truncation: nothing from a random point to the end of the sector. */
            const uint32_t at = below(r, 256U);
            memset(sector + at, 0, DB_SECTOR_USER_BYTES - at);
            break;
        }
        case 4: {
            /* Field duplication: copy one directory record or header run to another place. */
            const uint32_t size = 1U + below(r, 48U), from = below(r, 160U), to = below(r, 160U);
            memmove(sector + to, sector + from, size);
            break;
        }
        default:
            s->fail_lba = STORE_BASE + below(r, STORE_SECTORS + 2U);
            s->fail_status = (db_sector_status)(1U + below(r, 5U));
            break;
        }
    }
}

static int extent_sound(const dbdisc_extent *extent) {
    const uint64_t sectors = ((uint64_t)extent->size + 2047U) / 2048U;
    return (uint64_t)extent->lba <= DBDISC_MAX_LBA && sectors <= (uint64_t)DBDISC_MAX_LBA - extent->lba;
}

static int root_pass(uint64_t *hash, uint32_t *accepted, uint32_t *refused) {
    rng r = { SEED + 1U };
    *hash = HASH_INIT;
    *accepted = *refused = 0U;
    static store s;
    static const uint8_t name[8] = { 'B', 'O', 'O', 'T', '.', 'B', 'I', 'N' };
    for (uint32_t index = 0U; index < ROOT_CASES; ++index) {
        store_build(&s);
        if (index > 0U) store_mutate(&r, &s);
        dbdisc_extent extent;
        memset(&extent, SENTINEL, sizeof(extent));
        dbdisc_reason reason = DBDISC_NONE;
        /* The name is passed at exact size. */
        uint8_t *exact = malloc(sizeof(name));
        REQUIRE("root", index, exact != NULL);
        memcpy(exact, name, sizeof(name));
        const dbdisc_status status = dbdisc_find_root_file(store_read, &s, DBDISC_BOOT_VOLUME_LBA, exact,
                                                            sizeof(name), &extent, &reason);
        free(exact);
        REQUIRE("root", index, status_declared(status) && status != DBDISC_INVALID_ARGUMENT);
        *hash = hash_mix(*hash, (uint64_t)status);
        if (status != DBDISC_OK) {
            REQUIRE("root", index, reason != DBDISC_NONE && reason_declared(reason));
            REQUIRE("root", index, extent.lba == UINT32_C(0xA5A5A5A5) && extent.size == UINT32_C(0xA5A5A5A5));
            *hash = hash_mix(*hash, (uint64_t)reason);
            ++*refused;
            continue;
        }
        REQUIRE("root", index, extent_sound(&extent));
        *hash = hash_mix(*hash, extent.lba);
        *hash = hash_mix(*hash, extent.size);
        ++*accepted;
    }
    return 1;
}

/* ---- full boot into one reused machine ---- */

#define WINDOW 65536U

static int boot_pass(uint64_t *hash, uint32_t *accepted, uint32_t *refused) {
    rng r = { SEED + 2U };
    *hash = HASH_INIT;
    *accepted = *refused = 0U;
    static store s;
    static uint8_t before[WINDOW], after[WINDOW];
    db_machine *machine = NULL;
    REQUIRE("boot", 0U, db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK);
    for (uint32_t index = 0U; index < BOOT_CASES; ++index) {
        store_build(&s);
        if (index > 0U) store_mutate(&r, &s);
        db_snapshot state_before, state_after;
        const int observed = db_inspect(machine, &state_before) == DB_OK &&
                             db_read_memory(machine, DB_DISC_BOOT_ADDRESS, before, WINDOW) == DB_OK;
        if (!observed) { db_destroy(machine); }
        REQUIRE("boot", index, observed);
        dbdisc_boot_info info;
        memset(&info, SENTINEL, sizeof(info));
        info.reason = DBDISC_NONE;
        dbdisc_boot_info untouched = info;
        const dbdisc_status status = dbdisc_boot(store_read, &s, machine, &info);
        const int declared = status_declared(status) && status != DBDISC_INVALID_ARGUMENT;
        if (!declared) { db_destroy(machine); }
        REQUIRE("boot", index, declared);
        *hash = hash_mix(*hash, (uint64_t)status);
        if (status != DBDISC_OK) {
            int sound = info.reason != DBDISC_NONE && reason_declared(info.reason);
            untouched.reason = info.reason;
            sound = sound && memcmp(&info, &untouched, sizeof(info)) == 0;
            sound = sound && db_inspect(machine, &state_after) == DB_OK &&
                    db_read_memory(machine, DB_DISC_BOOT_ADDRESS, after, WINDOW) == DB_OK &&
                    memcmp(&state_before, &state_after, sizeof(state_before)) == 0 &&
                    memcmp(before, after, WINDOW) == 0;
            if (!sound) { db_destroy(machine); }
            REQUIRE("boot", index, sound);
            *hash = hash_mix(*hash, (uint64_t)info.reason);
            ++*refused;
            continue;
        }
        const int sound = info.reason == DBDISC_NONE && info.file_size <= DB_DISC_IMAGE_MAX - DB_DISC_BOOT_BYTES &&
                          info.span_length >= DB_DISC_BOOT_BYTES && info.boot_name[0] != '\0';
        if (!sound) { db_destroy(machine); }
        REQUIRE("boot", index, sound);
        *hash = hash_mix(*hash, info.file_lba);
        *hash = hash_mix(*hash, info.file_size);
        *hash = hash_mix(*hash, info.span_length);
        ++*accepted;
    }
    db_destroy(machine);
    return 1;
}

/* ---- plain ISO and raw images through a reused temporary file ---- */

#define RAW_BYTES 2352U
#define IMAGE_NAME "dbdisc-fuzz-image-"

static int image_fd = -1;
static char image_path[4096];

/* One cleanup for every exit: close and unlink the temporary file. */
static void image_cleanup(void) {
    if (image_fd >= 0) (void)close(image_fd);
    image_fd = -1;
    if (image_path[0] != '\0') (void)unlink(image_path);
    image_path[0] = '\0';
}

static int image_create(const char *folder) {
    const int count = snprintf(image_path, sizeof(image_path), "%s/" IMAGE_NAME "%ld.bin", folder, (long)getpid());
    if (count <= 0 || (size_t)count >= sizeof(image_path)) { image_path[0] = '\0'; return 0; }
    image_fd = open(image_path, O_CREAT | O_EXCL | O_RDWR | O_CLOEXEC, 0600);
    if (image_fd < 0) image_path[0] = '\0';
    return image_fd >= 0;
}

static uint8_t bcd(uint32_t v) { return (uint8_t)(((v / 10U) << 4) | (v % 10U)); }

static const uint32_t image_base[] = {
    45000U, 45000U, 45000U, 45000U, 45000U, 45000U, 45001U, 44999U, 0U, 1U,
    DBDISC_MAX_LBA - 1U, DBDISC_MAX_LBA, DBDISC_MAX_LBA + 1U, 0xFFFFFFFFU
};
#define IMAGE_BASES ((uint32_t)(sizeof(image_base) / sizeof(image_base[0])))

static int image_pass(uint64_t *hash, uint32_t *accepted, uint32_t *refused) {
    rng r = { SEED + 3U };
    *hash = HASH_INIT;
    *accepted = *refused = 0U;
    static store s;
    static uint8_t file[STORE_SECTORS * RAW_BYTES], before[WINDOW], after[WINDOW];
    static dbdisc_image sentinel_image;
    memset(&sentinel_image, SENTINEL, sizeof(sentinel_image));
    db_machine *machine = NULL;
    REQUIRE("image", 0U, image_fd >= 0 && db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK);
    for (uint32_t index = 0U; index < IMAGE_CASES; ++index) {
        store_build(&s);
        const int raw = index > 0U && below(&r, 2U) == 0U;
        if (index > 0U && below(&r, 2U) == 0U) store_mutate(&r, &s);
        const uint32_t size = raw ? RAW_BYTES : DB_SECTOR_USER_BYTES;
        size_t length = (size_t)STORE_SECTORS * size;
        for (uint32_t i = 0U; i < STORE_SECTORS; ++i) {
            uint8_t *at = file + (size_t)i * size;
            if (raw) {
                memset(at, 0, RAW_BYTES);
                memset(at + 1, 0xFF, 10U);
                const uint32_t frames = STORE_BASE + i + 150U;
                at[12] = bcd(frames / 4500U);
                at[13] = bcd((frames / 75U) % 60U);
                at[14] = bcd(frames % 75U);
                at[15] = 1U;
                memcpy(at + 16, s.sector[i], DB_SECTOR_USER_BYTES);
            } else {
                memcpy(at, s.sector[i], DB_SECTOR_USER_BYTES);
            }
        }
        uint32_t base = STORE_BASE;
        if (index > 0U) {
            base = image_base[below(&r, IMAGE_BASES)];
            const uint32_t ops = below(&r, 4U);
            for (uint32_t k = 0U; k < ops; ++k) {
                switch (below(&r, 4U)) {
                case 0: length = mutate_bytes(&r, file, length, length); break;
                case 1: length = (size_t)below(&r, STORE_SECTORS + 1U) * size; break;
                case 2: length = below(&r, (uint32_t)length + 1U); break;
                default:
                    if (raw) {
                        const size_t at = (size_t)below(&r, STORE_SECTORS) * size + 15U;
                        static const uint8_t modes[] = { 0U, 2U, 0xFFU, 0x81U };
                        if (at < length) file[at] = modes[below(&r, 4U)];
                    }
                    break;
                }
            }
        }
        REQUIRE("image", index, ftruncate(image_fd, 0) == 0 &&
                                (length == 0U || pwrite(image_fd, file, length, 0) == (ssize_t)length));
        dbdisc_image image;
        memset(&image, SENTINEL, sizeof(image));
        dbdisc_reason reason = DBDISC_NONE;
        const dbdisc_status opened = dbdisc_open_image(image_path, base, size, &image, &reason);
        const int declared = status_declared(opened) && opened != DBDISC_INVALID_ARGUMENT;
        if (!declared) { db_destroy(machine); }
        REQUIRE("image", index, declared);
        *hash = hash_mix(*hash, (uint64_t)opened);
        if (opened != DBDISC_OK) {
            const int sound = reason != DBDISC_NONE && reason_declared(reason) &&
                              memcmp(&image, &sentinel_image, sizeof(image)) == 0;
            if (!sound) { db_destroy(machine); }
            REQUIRE("image", index, sound);
            *hash = hash_mix(*hash, (uint64_t)reason);
            ++*refused;
            continue;
        }
        const dbdisc_table *table = dbdisc_image_table(&image);
        const int table_ok = table != NULL && table->count == 1U && table->track[0].start_lba == base &&
                             (uint64_t)table->track[0].sector_count * size == (uint64_t)length &&
                             table_sound(table) && (uint64_t)base + table->track[0].sector_count <= DBDISC_MAX_LBA;
        if (!table_ok) { dbdisc_close(&image); db_destroy(machine); }
        REQUIRE("image", index, table_ok);
        *hash = hash_mix(*hash, table->track[0].start_lba);
        *hash = hash_mix(*hash, table->track[0].sector_count);
        db_snapshot state_before, state_after;
        const int observed = db_inspect(machine, &state_before) == DB_OK &&
                             db_read_memory(machine, DB_DISC_BOOT_ADDRESS, before, WINDOW) == DB_OK;
        if (!observed) { dbdisc_close(&image); db_destroy(machine); }
        REQUIRE("image", index, observed);
        dbdisc_boot_info info;
        memset(&info, SENTINEL, sizeof(info));
        info.reason = DBDISC_NONE;
        dbdisc_boot_info untouched = info;
        const dbdisc_status status = dbdisc_boot(dbdisc_read_sector, &image, machine, &info);
        dbdisc_close(&image);
        const int booted_declared = status_declared(status) && status != DBDISC_INVALID_ARGUMENT;
        if (!booted_declared) { db_destroy(machine); }
        REQUIRE("image", index, booted_declared);
        *hash = hash_mix(*hash, (uint64_t)status);
        if (status != DBDISC_OK) {
            int sound = info.reason != DBDISC_NONE && reason_declared(info.reason);
            untouched.reason = info.reason;
            sound = sound && memcmp(&info, &untouched, sizeof(info)) == 0;
            sound = sound && db_inspect(machine, &state_after) == DB_OK &&
                    db_read_memory(machine, DB_DISC_BOOT_ADDRESS, after, WINDOW) == DB_OK &&
                    memcmp(&state_before, &state_after, sizeof(state_before)) == 0 &&
                    memcmp(before, after, WINDOW) == 0;
            if (!sound) { db_destroy(machine); }
            REQUIRE("image", index, sound);
            *hash = hash_mix(*hash, (uint64_t)info.reason);
            ++*refused;
            continue;
        }
        const int sound = info.reason == DBDISC_NONE && info.file_size <= DB_DISC_IMAGE_MAX - DB_DISC_BOOT_BYTES &&
                          info.span_length >= DB_DISC_BOOT_BYTES && info.boot_name[0] != '\0';
        if (!sound) { db_destroy(machine); }
        REQUIRE("image", index, sound);
        *hash = hash_mix(*hash, info.file_lba);
        *hash = hash_mix(*hash, info.file_size);
        *hash = hash_mix(*hash, info.span_length);
        ++*accepted;
    }
    db_destroy(machine);
    return 1;
}

typedef int (*pass_fn)(uint64_t *, uint32_t *, uint32_t *);

static int run_target(const char *name, pass_fn pass, uint32_t cases, uint32_t floor) {
    if (cases < floor) {
        (void)fprintf(stderr, "FAIL target=%s case count %" PRIu32 " is below the floor %" PRIu32 "\n", name, cases, floor);
        return 0;
    }
    uint64_t first = 0U, second = 0U;
    uint32_t accepted = 0U, refused = 0U, accepted2 = 0U, refused2 = 0U;
    if (!pass(&first, &accepted, &refused) || !pass(&second, &accepted2, &refused2)) return 0;
    if (first != second || accepted != accepted2 || refused != refused2) {
        (void)fprintf(stderr, "FAIL seed=0x%08" PRIX32 " target=%s the two passes differ\n", SEED, name);
        return 0;
    }
    if (accepted == 0U || refused == 0U || accepted + refused != cases) {
        (void)fprintf(stderr, "FAIL seed=0x%08" PRIX32 " target=%s vacuous or miscounted sweep: accepted=%" PRIu32
                              " refused=%" PRIu32 "\n", SEED, name, accepted, refused);
        return 0;
    }
    (void)printf("CONTROL fuzz-%s cases=%" PRIu32 " accepted-and-refused-both-seen repeatable\n", name, cases);
    return 1;
}

int main(int argc, char **argv) {
    const char *environment = getenv("TMPDIR");
    const char *folder = argc > 1 ? argv[1] : (environment != NULL && environment[0] != '\0' ? environment : "/tmp");
    int ok = 1;
    ok = run_target("gdi", gdi_pass, GDI_CASES, 5000U) && ok;
    ok = ok && run_target("root", root_pass, ROOT_CASES, 5000U);
    ok = ok && run_target("boot", boot_pass, BOOT_CASES, 64U);
    if (ok && !image_create(folder)) {
        (void)fprintf(stderr, "FAIL target=image the temporary file could not be created\n");
        ok = 0;
    }
    ok = ok && run_target("image", image_pass, IMAGE_CASES, 64U);
    image_cleanup();
    if (!ok || failed_target != 0) {
        if (failed_name != NULL) (void)fprintf(stderr, "failed target: %s\n", failed_name);
        return 1;
    }
    (void)printf("PASS: disc_fuzz cases=%" PRIu32 "\n", GDI_CASES + ROOT_CASES + BOOT_CASES + IMAGE_CASES);
    return 0;
}
