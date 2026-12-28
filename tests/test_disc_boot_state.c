/* Private-state check for the disc boot profile. It boots a generated GDI through a recording
 * sector reader, prints every private field the boot sets, and then proves four properties:
 * reset replays the booted machine, a boot from the recorded sectors alone (disc files closed)
 * gives the same machine, and a refused boot changes nothing. The program holds no expected
 * state values; tests/test_disc_handoff.py compares the printed lines with the declared list.
 *
 * Usage: db-disc-boot-state DISC.gdi OTHER.gdi (the second disc feeds the replacement and instance cases)
 * Output lines: STATE name 0xVALUE, OUTSIDE count, SPAN address length hex, DELTA stage name first last,
 * SERIAL first last hex hex, UNIT reason, LIFECYCLE case, PASS. */
#include "dreamblast_disc_internal.h"
#include "db_internal.h"

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SECTORS 256U
#define FAIL_NONE UINT32_MAX

#define CASE(name, condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL case=%s %s:%d: %s\n", (name), __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

/* Every sector the boot unit asked for, kept in memory so a later boot needs no files. */
typedef struct recording {
    dbdisc_image *image;
    uint32_t count;
    uint32_t lba[MAX_SECTORS];
    uint8_t data[MAX_SECTORS][DB_SECTOR_USER_BYTES];
} recording;

typedef struct replay {
    const recording *source;
    uint32_t fail_lba;
} replay;

static db_sector_status recording_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out,
                                       size_t capacity) {
    recording *rec = context;
    const db_sector_status status = dbdisc_read_sector(rec->image, lba, form, out, capacity);
    if (status != DB_SECTOR_OK || form != DB_SECTOR_USER_2048) return status;
    for (uint32_t i = 0U; i < rec->count; ++i)
        if (rec->lba[i] == lba) return status;
    if (rec->count < MAX_SECTORS) {
        rec->lba[rec->count] = lba;
        memcpy(rec->data[rec->count], out, DB_SECTOR_USER_BYTES);
        ++rec->count;
    }
    return status;
}

static db_sector_status replay_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out,
                                    size_t capacity) {
    const replay *rep = context;
    if (form != DB_SECTOR_USER_2048 || capacity < DB_SECTOR_USER_BYTES) return DB_SECTOR_INVALID_ARGUMENT;
    if (lba == rep->fail_lba) return DB_SECTOR_IO_ERROR;
    for (uint32_t i = 0U; i < rep->source->count; ++i) {
        if (rep->source->lba[i] == lba) {
            memcpy(out, rep->source->data[i], DB_SECTOR_USER_BYTES);
            return DB_SECTOR_OK;
        }
    }
    return DB_SECTOR_OUT_OF_RANGE;
}

/* A synthetic disc: boot sector, descriptor and root directory naming one boot file of declared_size
 * bytes at FILE_LBA. The file sectors are a pattern; nothing is written to disk. */
#define SYNTH_ROOT (DBDISC_BOOT_VOLUME_LBA + 20U)
#define SYNTH_FILE 45200U

static void put_le32(uint8_t *p, uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i) p[i] = (uint8_t)(value >> (8U * i));
}

static db_sector_status synthetic_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out,
                                       size_t capacity) {
    const uint32_t declared = *(const uint32_t *)context;
    if (form != DB_SECTOR_USER_2048 || capacity < DB_SECTOR_USER_BYTES) return DB_SECTOR_INVALID_ARGUMENT;
    memset(out, 0xa5, DB_SECTOR_USER_BYTES);
    if (lba >= DBDISC_BOOT_VOLUME_LBA && lba < DBDISC_BOOT_VOLUME_LBA + DBDISC_BOOT_SECTORS) {
        if (lba == DBDISC_BOOT_VOLUME_LBA) {
            memcpy(out, "SEGA SEGAKATANA ", 16U);
            memcpy(out + 0x60, "1ST_READ.BIN    ", 16U);
        }
    } else if (lba == DBDISC_BOOT_VOLUME_LBA + 16U) {
        memset(out, 0, DB_SECTOR_USER_BYTES);
        out[0] = 1U;
        memcpy(out + 1, "CD001", 5U);
        out[6] = 1U;
        out[129] = 0x08U;
        out[156] = 34U;
        put_le32(out + 158, SYNTH_ROOT);
        put_le32(out + 166, DB_SECTOR_USER_BYTES);
    } else if (lba == SYNTH_ROOT) {
        memset(out, 0, DB_SECTOR_USER_BYTES);
        out[0] = 46U;
        put_le32(out + 2, SYNTH_FILE);
        put_le32(out + 10, declared);
        out[32] = 12U;
        memcpy(out + 33, "1ST_READ.BIN", 12U);
    } else if (lba < SYNTH_FILE || lba >= SYNTH_FILE + (declared + DB_SECTOR_USER_BYTES - 1U) / DB_SECTOR_USER_BYTES) {
        return DB_SECTOR_OUT_OF_RANGE;
    }
    return DB_SECTOR_OK;
}

/* Boots a synthetic disc whose boot file has the given size; returns the status and fills info. */
static dbdisc_status synthetic_boot(uint32_t size, dbdisc_boot_info *info) {
    db_machine *machine = NULL;
    memset(info, 0, sizeof(*info));
    if (db_create(DB_DISC_PROFILE_ID, &machine) != DB_OK) return DBDISC_INVALID_ARGUMENT;
    const dbdisc_status status = dbdisc_boot(synthetic_read, &size, machine, info);
    db_destroy(machine);
    return status;
}

/* The whole private struct, with the owned buffer pointers cleared so two machines compare. */
static void copy_struct(const db_machine *machine, db_machine *out) {
    memcpy(out, machine, sizeof(*out));
    out->scene_ram = NULL;
    out->scene_image = NULL;
    out->scene_vram = NULL;
    out->scene_sound_ram = NULL;
    out->bus = NULL;
    out->gd.read = NULL; /* host reader and context are not part of the machine's own state */
    out->gd.context = NULL;
}

/* The six BIOS vector words sit at these RAM offsets; each holds 0xFFFFFF00 | offset. */
static const uint32_t VECTOR_OFFSETS[6] = {0xB0U, 0xB4U, 0xB8U, 0xBCU, 0xC0U, 0xE0U};

static uint32_t word_at(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) | ((uint32_t)bytes[3] << 24U);
}

static int in_vector_word(uint32_t offset) {
    for (unsigned i = 0U; i < 6U; ++i)
        if (offset >= VECTOR_OFFSETS[i] && offset < VECTOR_OFFSETS[i] + 4U) return 1;
    return 0;
}

static int ram_copy(const db_machine *machine, uint8_t *out) {
    return db_read_memory(machine, DB_SCENE_RAM_BASE, out, DB_SCENE_RAM_SIZE) == DB_OK;
}

static void state_line(const char *name, uint64_t value) {
    (void)printf("STATE %s 0x%08" PRIX64 "\n", name, value);
}

static void print_state(const db_machine *m) {
    const db_snapshot *s = &m->state;
    char name[16];
    state_line("pc", s->pc);
    state_line("sr", m->sr);
    state_line("fpscr", m->fpscr);
    state_line("vbr", m->vbr);
    state_line("pr", m->pr);
    state_line("t", s->t);
    for (unsigned i = 0U; i < 16U; ++i) {
        (void)snprintf(name, sizeof(name), "r%u", i);
        state_line(name, s->gpr[i]);
    }
    state_line("gbr", m->gbr);
    state_line("mach", m->mach);
    state_line("macl", m->macl);
    state_line("ssr", m->ssr);
    state_line("spc", m->spc);
    state_line("sgr", m->sgr);
    for (unsigned i = 0U; i < 8U; ++i) {
        (void)snprintf(name, sizeof(name), "bank%u", i);
        state_line(name, m->bank[i]);
    }
    for (unsigned i = 0U; i < 32U; ++i) {
        (void)snprintf(name, sizeof(name), "fr%u", i);
        state_line(name, m->fr[i]);
    }
    state_line("fpul", m->fpul);
    state_line("tra", m->tra);
    state_line("expevt", m->expevt);
    state_line("intevt", m->intevt);
    state_line("tmu_tcor", m->tmu_tcor);
    state_line("tmu_tcnt", m->tmu_tcnt);
    state_line("tmu_str0", m->tmu_str0);
    state_line("tmu_tcr", m->tmu_tcr);
    state_line("tmu_ipra", m->tmu_ipra);
    state_line("tmu_armed", m->tmu_armed);
    state_line("loaded", s->loaded);
    state_line("retired", s->retired);
    state_line("pending_branch", s->pending_branch);
    state_line("branch_target", s->branch_target);
    state_line("serial_pending", m->serial_pending);
}

/* Boots, then compares the machine with the reference struct and RAM. */
static int same_as(const db_machine *machine, const db_machine *reference, const uint8_t *reference_ram,
                   db_machine *scratch, uint8_t *ram) {
    copy_struct(machine, scratch);
    return ram_copy(machine, ram) && memcmp(scratch, reference, sizeof(*scratch)) == 0 &&
           memcmp(ram, reference_ram, DB_SCENE_RAM_SIZE) == 0;
}

/* The boot-time atomicity matrix. Every row copies the recorded sectors, applies one change, boots the
 * given machine and requires the exact status and reason, an info block that changed only in reason,
 * and a machine and RAM equal to the reference taken before the attempt. */
enum { M_FAIL_BOOT, M_ID, M_SLASH, M_BLANK, M_DESCRIPTOR, M_ROOT_RANGE, M_DIRECTORY, M_UNSUPPORTED,
       M_FILE_RANGE, M_MISSING, M_EMPTY, M_LARGE, M_FAIL_FILE, M_MEMORY, M_MEMORY_FIRST, M_ROWS };

/* A planted control: the third argument names a unit-level case to leave out, so the handoff test can
 * prove a missing case, and not only a missing printed line, is refused. */
static const char *skipped_case = NULL;

static int skips(const char *name) { return skipped_case != NULL && strcmp(skipped_case, name) == 0; }

static void *failing_allocator(size_t count, size_t size) {
    (void)count;
    (void)size;
    return NULL;
}

static int locate_record(const recording *rec, const dbdisc_boot_info *info, uint32_t *index, uint32_t *offset) {
    uint32_t pvd = MAX_SECTORS;
    for (uint32_t i = 0U; i < rec->count; ++i)
        if (rec->lba[i] == DBDISC_BOOT_VOLUME_LBA + 16U) pvd = i;
    if (pvd == MAX_SECTORS) return 0;
    const uint32_t root = rec->data[pvd][158] | ((uint32_t)rec->data[pvd][159] << 8);
    const size_t length = strlen(info->boot_name);
    for (uint32_t i = 0U; i < rec->count; ++i) {
        if (rec->lba[i] < root || rec->lba[i] >= root + 2U) continue;
        for (uint32_t p = 33U; p + length <= DB_SECTOR_USER_BYTES; ++p) {
            if (rec->data[i][p - 1U] >= length && memcmp(rec->data[i] + p, info->boot_name, length) == 0) {
                *index = i;
                *offset = p - 33U;
                return 1;
            }
        }
    }
    return 0;
}

static int matrix(const char *tag, db_machine *machine, const recording *rec, const dbdisc_boot_info *good,
                  const db_machine *reference, const uint8_t *reference_ram, db_machine *scratch, uint8_t *ram) {
    static recording work;
    uint32_t pvd = MAX_SECTORS, boot = MAX_SECTORS, dir = MAX_SECTORS, at = 0U;
    for (uint32_t i = 0U; i < rec->count; ++i) {
        if (rec->lba[i] == DBDISC_BOOT_VOLUME_LBA + 16U) pvd = i;
        if (rec->lba[i] == DBDISC_BOOT_VOLUME_LBA) boot = i;
    }
    CASE(tag, pvd < MAX_SECTORS && boot < MAX_SECTORS && locate_record(rec, good, &dir, &at));
    for (unsigned row = 0U; row < M_ROWS; ++row) {
        memcpy(&work, rec, sizeof(work));
        dbdisc_status want = DBDISC_REFUSED;
        dbdisc_reason why = DBDISC_NONE;
        uint32_t fail = FAIL_NONE;
        dbdisc_allocator allocate = calloc;
        uint8_t *d = work.data[dir] + at;
        if (row == M_MEMORY && skips("out_of_memory")) continue;
        switch (row) {
        case M_FAIL_BOOT: fail = DBDISC_BOOT_VOLUME_LBA; why = DBDISC_NO_BOOT_SECTOR; break;
        case M_ID: work.data[boot][15] ^= 1U; why = DBDISC_BAD_HARDWARE_ID; break;
        case M_SLASH: work.data[boot][0x61] = '/'; why = DBDISC_BAD_BOOT_NAME; break;
        case M_BLANK: memset(work.data[boot] + 0x60, ' ', 16U); why = DBDISC_BAD_BOOT_NAME; break;
        case M_DESCRIPTOR: work.data[pvd][1] = 'X'; why = DBDISC_BAD_VOLUME_DESCRIPTOR; break;
        case M_ROOT_RANGE: put_le32(work.data[pvd] + 158, 0x00FFFFFFU); why = DBDISC_DISC_RANGE; break;
        case M_DIRECTORY: d[0] = 16U; why = DBDISC_BAD_DIRECTORY; break;
        case M_UNSUPPORTED: d[25] |= 0x80U; why = DBDISC_UNSUPPORTED_RECORD; break;
        case M_FILE_RANGE: put_le32(d + 2, 0x00FFFFFFU); why = DBDISC_DISC_RANGE; break;
        case M_MISSING: d[33] ^= 1U; why = DBDISC_BOOT_FILE_MISSING; break;
        case M_EMPTY: put_le32(d + 10, 0U); why = DBDISC_BOOT_FILE_EMPTY; break;
        case M_LARGE: put_le32(d + 10, DB_DISC_IMAGE_MAX - DB_DISC_BOOT_BYTES + 1U); why = DBDISC_BOOT_FILE_TOO_LARGE; break;
        case M_FAIL_FILE: fail = good->file_lba; why = DBDISC_SECTOR_READ; break;
        case M_MEMORY: allocate = failing_allocator; want = DBDISC_RESOURCE_EXHAUSTED; why = DBDISC_OUT_OF_MEMORY; break;
        default: /* the allocation precedes the file reads, so both faults together name the allocation */
            allocate = failing_allocator; fail = good->file_lba; want = DBDISC_RESOURCE_EXHAUSTED;
            why = DBDISC_OUT_OF_MEMORY; break;
        }
        const replay changed = {&work, fail};
        dbdisc_boot_info info, expected;
        memset(&info, 0xA5, sizeof(info));
        memcpy(&expected, &info, sizeof(info));
        expected.reason = why;
        CASE(dbdisc_reason_name(why), dbdisc_boot_alloc(replay_read, (void *)&changed, machine, &info, allocate) == want);
        CASE(dbdisc_reason_name(why), memcmp(&info, &expected, sizeof(info)) == 0);
        CASE(dbdisc_reason_name(why), same_as(machine, reference, reference_ram, scratch, ram));
        /* The line is printed here, after the case that proves the reason has passed. */
        if (row == M_MEMORY) (void)printf("UNIT out_of_memory %s\n", tag);
    }
    if (!skips("load_refused")) {
        /* load_refused: the diagnostic profile cannot hold the span, and the whole machine, which holds its
         * own 256 byte RAM inside the struct, stays as it was. */
        static db_machine diagnostic_reference;
        db_machine *small = NULL;
        CASE(tag, db_create(DB_PROFILE_ID, &small) == DB_OK);
        copy_struct(small, &diagnostic_reference);
        const replay whole = {rec, FAIL_NONE};
        dbdisc_boot_info info, expected;
        memset(&info, 0xA5, sizeof(info));
        memcpy(&expected, &info, sizeof(info));
        expected.reason = DBDISC_LOAD_REFUSED;
        CASE("load_refused", dbdisc_boot(replay_read, (void *)&whole, small, &info) == DBDISC_REFUSED);
        CASE("load_refused", memcmp(&info, &expected, sizeof(info)) == 0);
        copy_struct(small, scratch);
        CASE("load_refused", memcmp(scratch, &diagnostic_reference, sizeof(*scratch)) == 0);
        db_destroy(small);
        (void)printf("UNIT load_refused %s\n", tag);
    }
    return 0;
}

/* A disc boot against a direct load of the same boot file at the program entry, both on the
 * disc profile. The two may differ only in the named struct ranges below and in the 32 KiB boot-sector
 * region of RAM; every difference found is printed as a DELTA line for the handoff test to compare with
 * the declared list. The program holds no expected value; any other difference fails with its offset. */
#define NO_ADDRESS UINT32_MAX
#define REGION_FIRST (DB_DISC_BOOT_ADDRESS - DB_SCENE_RAM_BASE)
#define REGION_END (REGION_FIRST + DB_DISC_BOOT_BYTES)

typedef struct mask_range {
    const char *name;
    size_t offset, size;
} mask_range;

static const mask_range MASKS[] = {
    {"retained_span_address", offsetof(db_machine, image_address), sizeof(uint32_t)},
    {"retained_span_length", offsetof(db_machine, image_length), sizeof(size_t)},
};

static void delta(const char *stage, const char *name, uint32_t first, uint32_t last) {
    if (first == NO_ADDRESS) {
        (void)printf("DELTA %s %s - -\n", stage, name);
    } else {
        (void)printf("DELTA %s %s 0x%08" PRIX32 " 0x%08" PRIX32 "\n", stage, name, first, last);
    }
}

static int relate(const char *stage, const recording *rec, const db_machine *d, const db_machine *e,
                  db_machine *sd, db_machine *se, uint8_t *ram_d, uint8_t *ram_e) {
    CASE(stage, ram_copy(d, ram_d) && ram_copy(e, ram_e));
    uint32_t vector_bytes_d = 0U, vector_bytes_e = 0U;
    for (unsigned v = 0U; v < 6U; ++v) {
        CASE(stage, word_at(ram_d + VECTOR_OFFSETS[v]) == word_at(ram_e + VECTOR_OFFSETS[v]) &&
                        word_at(ram_e + VECTOR_OFFSETS[v]) == (UINT32_C(0xFFFFFF00) | VECTOR_OFFSETS[v]));
        for (unsigned byte = 0U; byte < 4U; ++byte) {
            vector_bytes_d += ram_d[VECTOR_OFFSETS[v] + byte] != 0U;
            vector_bytes_e += ram_e[VECTOR_OFFSETS[v] + byte] != 0U;
        }
    }
    CASE(stage, vector_bytes_d == 24U && vector_bytes_e == 24U);
    copy_struct(d, sd);
    copy_struct(e, se);
    /* The masked pair prints both values (disc side first) so the handoff test can bound the difference. */
    const uint32_t disc_value[] = {d->image_address, (uint32_t)d->image_length};
    const uint32_t direct_value[] = {e->image_address, (uint32_t)e->image_length};
    for (size_t m = 0U; m < sizeof(MASKS) / sizeof(MASKS[0]); ++m) {
        uint8_t *a = (uint8_t *)sd + MASKS[m].offset, *b = (uint8_t *)se + MASKS[m].offset;
        if (memcmp(a, b, MASKS[m].size) != 0) {
            delta(stage, MASKS[m].name, disc_value[m], direct_value[m]);
            memset(a, 0, MASKS[m].size);
            memset(b, 0, MASKS[m].size);
        }
    }
    const uint8_t *pa = (const uint8_t *)sd, *pb = (const uint8_t *)se;
    for (size_t i = 0U; i < sizeof(*sd); ++i) {
        if (pa[i] != pb[i]) {
            (void)fprintf(stderr, "FAIL case=%s struct differs at byte offset %zu\n", stage, i);
            return 1;
        }
    }
    uint32_t first = NO_ADDRESS, last = NO_ADDRESS;
    CASE(stage, memcmp(ram_d, ram_e, REGION_FIRST) == 0);
    CASE(stage, memcmp(ram_d + REGION_END, ram_e + REGION_END, DB_SCENE_RAM_SIZE - REGION_END) == 0);
    for (uint32_t i = REGION_FIRST; i < REGION_END; ++i) {
        if (ram_d[i] == ram_e[i]) continue;
        if (first == NO_ADDRESS) first = DB_SCENE_RAM_BASE + i;
        last = DB_SCENE_RAM_BASE + i;
    }
    if (first != NO_ADDRESS) delta(stage, "boot_sector_region", first, last);
    /* Inside the region the direct load holds zeros, and the disc boot holds the retained boot sector. */
    for (uint32_t i = REGION_FIRST; i < REGION_END; ++i) CASE(stage, ram_e[i] == 0U);
    /* The span records differ exactly as declared: the disc span starts at the boot sector address and is
     * longer by exactly the boot-sector region; the direct span starts at the program entry. */
    CASE(stage, d->image_address == DB_DISC_BOOT_ADDRESS && e->image_address == DB_PROGRAM_ENTRY &&
                    d->image_length == e->image_length + DB_DISC_BOOT_BYTES);
    CASE(stage, d->image_length >= DB_DISC_BOOT_BYTES && memcmp(d->scene_image, ram_d + REGION_FIRST, DB_DISC_BOOT_BYTES) == 0);
    if (rec != NULL) {
        for (uint32_t k = 0U; k < DBDISC_BOOT_SECTORS; ++k) {
            uint32_t at = MAX_SECTORS;
            for (uint32_t i = 0U; i < rec->count; ++i)
                if (rec->lba[i] == DBDISC_BOOT_VOLUME_LBA + k) at = i;
            CASE(stage, at < MAX_SECTORS &&
                            memcmp(rec->data[at], ram_d + REGION_FIRST + k * DB_SECTOR_USER_BYTES, DB_SECTOR_USER_BYTES) == 0);
        }
    }
    /* The retained images compared byte for byte at the same RAM address; a byte one side lacks differs. */
    const uint32_t d_at = d->image_address - DB_SCENE_RAM_BASE, e_at = e->image_address - DB_SCENE_RAM_BASE;
    const uint32_t d_end = d_at + (uint32_t)d->image_length, e_end = e_at + (uint32_t)e->image_length;
    first = NO_ADDRESS;
    last = NO_ADDRESS;
    for (uint32_t o = d_at < e_at ? d_at : e_at; o < (d_end > e_end ? d_end : e_end); ++o) {
        const int in_d = o >= d_at && o < d_end, in_e = o >= e_at && o < e_end;
        if (!in_d && !in_e) continue;
        if (in_d == in_e && d->scene_image[o - d_at] == e->scene_image[o - e_at]) continue;
        if (first == NO_ADDRESS) first = DB_SCENE_RAM_BASE + o;
        last = DB_SCENE_RAM_BASE + o;
    }
    if (first != NO_ADDRESS) delta(stage, "retained_span_bytes", first, last);
    for (size_t k = d->image_length; k < d->image_capacity; ++k) CASE(stage, d->scene_image[k] == 0U);
    for (size_t k = e->image_length; k < e->image_capacity; ++k) CASE(stage, e->scene_image[k] == 0U);
    return 0;
}

/* After a run on both machines: the drained streams have the same length and counters, and differ only
 * in the bytes the guest read from the boot-sector region. */
static int serial_relation(db_machine *d, db_machine *e) {
    static uint8_t sa[DB_SERIAL_CAPACITY], sb[DB_SERIAL_CAPACITY];
    db_serial_snapshot na, nb;
    CASE("drain", db_drain_serial(d, sa, sizeof(sa), &na) == DB_OK && db_drain_serial(e, sb, sizeof(sb), &nb) == DB_OK);
    CASE("serial-counters", na.copied != 0U && na.copied == nb.copied && na.pending == nb.pending &&
                                na.start_offset == nb.start_offset && na.end_offset == nb.end_offset &&
                                na.bit_rate_register == nb.bit_rate_register);
    uint32_t first = NO_ADDRESS, last = NO_ADDRESS;
    for (uint32_t i = 0U; i < na.copied; ++i) {
        if (sa[i] == sb[i]) continue;
        if (first == NO_ADDRESS) first = i;
        last = i;
    }
    if (first != NO_ADDRESS) {
        (void)printf("SERIAL %" PRIu32 " %" PRIu32 " ", first, last);
        for (uint32_t i = first; i <= last; ++i) (void)printf("%02x", (unsigned)sa[i]);
        (void)putchar(' ');
        for (uint32_t i = first; i <= last; ++i) (void)printf("%02x", (unsigned)sb[i]);
        (void)putchar('\n');
        delta("run", "serial_prefix", NO_ADDRESS, NO_ADDRESS);
    }
    return 0;
}

/* Builds the direct-load machine from the boot file read independently of the boot unit, then relates
 * it to the disc-booted machine at load time, after a run and after a reset. */
static int direct_load(dbdisc_image *image, const recording *rec, const dbdisc_boot_info *info, db_machine *booted,
                       db_machine *sd, db_machine *se, uint8_t *ram_d, uint8_t *ram_e) {
    const uint32_t size = info->file_size, padded = size + (size & 1U);
    uint8_t *bytes = calloc(1U, (size_t)padded + DB_SECTOR_USER_BYTES);
    uint8_t sector[DB_SECTOR_USER_BYTES];
    CASE("direct-alloc", bytes != NULL);
    for (uint32_t done = 0U; done < size; done += DB_SECTOR_USER_BYTES) {
        const uint32_t left = size - done;
        CASE("direct-read", dbdisc_read_sector(image, info->file_lba + done / DB_SECTOR_USER_BYTES, DB_SECTOR_USER_2048,
                                               sector, sizeof(sector)) == DB_SECTOR_OK);
        memcpy(bytes + done, sector, left < DB_SECTOR_USER_BYTES ? left : DB_SECTOR_USER_BYTES);
    }
    db_machine *direct = NULL;
    db_run_result result_d, result_e;
    CASE("direct-create", db_create(DB_DISC_PROFILE_ID, &direct) == DB_OK);
    CASE("direct-load", db_load(direct, bytes, padded, DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
    free(bytes);
    CASE("delta-load", relate("load", rec, booted, direct, sd, se, ram_d, ram_e) == 0);
    CASE("direct-run", db_run(booted, DB_MAX_BUDGET, &result_d) == DB_OK && db_run(direct, DB_MAX_BUDGET, &result_e) == DB_OK &&
                           result_d.stop == DB_STOP_PROGRAM_RETURN && result_e.stop == DB_STOP_PROGRAM_RETURN);
    CASE("direct-serial", serial_relation(booted, direct) == 0);
    CASE("delta-run", relate("run", NULL, booted, direct, sd, se, ram_d, ram_e) == 0);
    CASE("direct-reset", db_reset(booted) == DB_OK && db_reset(direct) == DB_OK);
    CASE("delta-reset", relate("reset", rec, booted, direct, sd, se, ram_d, ram_e) == 0);
    db_destroy(direct);
    return 0;
}

/* Boot lifecycle: reset with the disc closed, disc replacement, a refused replacement and interleaved
 * instances. Each case prints one LIFECYCLE line once it has passed. */
typedef struct counting {
    replay inner;
    uint32_t calls;
} counting;

static db_sector_status counting_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out, size_t capacity) {
    counting *count = context;
    ++count->calls;
    return replay_read(&count->inner, lba, form, out, capacity);
}

typedef struct outcome {
    uint32_t length;
    uint8_t bytes[DB_SERIAL_CAPACITY];
    uint64_t retired;
} outcome;

static int equal_images(const db_machine *a, const db_machine *b) {
    return a->image_capacity == b->image_capacity && memcmp(a->scene_image, b->scene_image, a->image_capacity) == 0;
}

static int run_to_return(db_machine *machine) {
    db_run_result result;
    return db_run(machine, DB_MAX_BUDGET, &result) == DB_OK && result.stop == DB_STOP_PROGRAM_RETURN;
}

static int finish(db_machine *machine, outcome *out) {
    db_serial_snapshot snapshot;
    CASE("finish", db_drain_serial(machine, out->bytes, sizeof(out->bytes), &snapshot) == DB_OK && snapshot.pending == 0U);
    out->length = snapshot.copied;
    out->retired = machine->state.retired;
    return 0;
}

static int boot_recorded(const recording *rec, db_machine **machine) {
    const replay whole = {rec, FAIL_NONE};
    dbdisc_boot_info info;
    return db_create(DB_DISC_PROFILE_ID, machine) == DB_OK &&
           dbdisc_boot(replay_read, (void *)&whole, *machine, &info) == DBDISC_OK;
}

static int reset_after_close(const recording *rec, db_machine *reference, db_machine *scratch, uint8_t *reference_ram,
                             uint8_t *ram) {
    counting witness = {{rec, FAIL_NONE}, 0U};
    db_machine *machine = NULL;
    dbdisc_boot_info info;
    CASE("close-create", db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK);
    CASE("close-boot", dbdisc_boot(counting_read, &witness, machine, &info) == DBDISC_OK && witness.calls != 0U);
    const uint32_t after_boot = witness.calls;
    copy_struct(machine, reference);
    CASE("close-ram", ram_copy(machine, reference_ram));
    CASE("close-run", run_to_return(machine));
    CASE("close-reset", db_reset(machine) == DB_OK);
    CASE("close-same", same_as(machine, reference, reference_ram, scratch, ram));
    CASE("close-no-callback", witness.calls == after_boot);
    db_destroy(machine);
    (void)puts("LIFECYCLE reset-after-close");
    return 0;
}

static int replace_disc(const char *first, const char *other, db_machine *reference, db_machine *scratch,
                        uint8_t *reference_ram, uint8_t *ram) {
    dbdisc_image one, two;
    dbdisc_reason why = DBDISC_NONE;
    dbdisc_boot_info info;
    db_machine *fresh = NULL, *moved = NULL;
    CASE("replace-open", dbdisc_open(first, &one, &why) == DBDISC_OK && dbdisc_open(other, &two, &why) == DBDISC_OK);
    CASE("replace-fresh", db_create(DB_DISC_PROFILE_ID, &fresh) == DB_OK &&
                              dbdisc_boot(dbdisc_read_sector, &two, fresh, &info) == DBDISC_OK);
    copy_struct(fresh, reference);
    CASE("replace-ram", ram_copy(fresh, reference_ram));
    CASE("replace-first", db_create(DB_DISC_PROFILE_ID, &moved) == DB_OK &&
                              dbdisc_boot(dbdisc_read_sector, &one, moved, &info) == DBDISC_OK && run_to_return(moved));
    dbdisc_close(&one);
    CASE("replace-boot", dbdisc_boot(dbdisc_read_sector, &two, moved, &info) == DBDISC_OK);
    CASE("replace-same", same_as(moved, reference, reference_ram, scratch, ram) && equal_images(moved, fresh));
    dbdisc_close(&two);
    db_destroy(fresh);
    db_destroy(moved);
    (void)puts("LIFECYCLE replace");
    return 0;
}

static int read_three(dbdisc_image *image, const dbdisc_boot_info *info, uint8_t out[3][DB_SECTOR_USER_BYTES]) {
    const uint32_t lbas[3] = {DBDISC_BOOT_VOLUME_LBA, DBDISC_BOOT_VOLUME_LBA + 16U, info->file_lba};
    for (unsigned i = 0U; i < 3U; ++i)
        if (dbdisc_read_sector(image, lbas[i], DB_SECTOR_USER_2048, out[i], DB_SECTOR_USER_BYTES) != DB_SECTOR_OK) return 0;
    return 1;
}

static int refused_replace(const char *first, const recording *other, db_machine *reference, db_machine *scratch,
                           uint8_t *reference_ram, uint8_t *ram) {
    static recording corrupted;
    static uint8_t before[3][DB_SECTOR_USER_BYTES], now[3][DB_SECTOR_USER_BYTES];
    dbdisc_image one, probe;
    dbdisc_reason why = DBDISC_NONE;
    dbdisc_boot_info info, refused;
    db_machine *machine = NULL;
    char sibling[4096];
    CASE("refused-open", dbdisc_open(first, &one, &why) == DBDISC_OK);
    CASE("refused-boot", db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK &&
                             dbdisc_boot(dbdisc_read_sector, &one, machine, &info) == DBDISC_OK && run_to_return(machine));
    copy_struct(machine, reference);
    CASE("refused-ram", ram_copy(machine, reference_ram));
    CASE("refused-sectors", read_three(&one, &info, before));
    const dbdisc_image open_before = one;
    /* (a) an open of a name that does not exist, beside the first disc, is refused by name. */
    const char *slash = strrchr(first, '/');
    const size_t folder = slash == NULL ? 0U : (size_t)(slash - first) + 1U;
    CASE("refused-name", folder + 16U < sizeof(sibling));
    memcpy(sibling, first, folder);
    memcpy(sibling + folder, "no-such-disc.gdi", 17U);
    CASE("refused-open-missing", dbdisc_open(sibling, &probe, &why) == DBDISC_REFUSED && why == DBDISC_GDI_UNREADABLE &&
                                     strcmp(dbdisc_reason_name(why), "gdi_unreadable") == 0);
    CASE("refused-open-same", memcmp(&one, &open_before, sizeof(one)) == 0 && read_three(&one, &info, now) &&
                                  memcmp(now, before, sizeof(now)) == 0 &&
                                  same_as(machine, reference, reference_ram, scratch, ram));
    /* (b) a boot of the other disc whose hardware id is wrong is refused and changes nothing. */
    memcpy(&corrupted, other, sizeof(corrupted));
    uint32_t index = MAX_SECTORS;
    for (uint32_t i = 0U; i < corrupted.count; ++i)
        if (corrupted.lba[i] == DBDISC_BOOT_VOLUME_LBA) index = i;
    CASE("refused-sector", index < MAX_SECTORS);
    corrupted.data[index][15] ^= 0x01U;
    const replay bad = {&corrupted, FAIL_NONE};
    memset(&refused, 0, sizeof(refused));
    CASE("refused-boot-other", dbdisc_boot(replay_read, (void *)&bad, machine, &refused) == DBDISC_REFUSED &&
                                   refused.reason == DBDISC_BAD_HARDWARE_ID);
    memset(now, 0, sizeof(now));
    CASE("refused-boot-same", same_as(machine, reference, reference_ram, scratch, ram) && read_three(&one, &info, now) &&
                                  memcmp(now, before, sizeof(now)) == 0 && memcmp(&one, &open_before, sizeof(one)) == 0);
    dbdisc_close(&one);
    db_destroy(machine);
    (void)puts("LIFECYCLE refused-replace");
    return 0;
}

/* Three machines in interleaved slices of seven instructions: two on the first disc, one on the other,
 * the third created after the others have run and the second destroyed before it finishes. */
static int second_instance(const recording *first, const recording *other) {
    static outcome solo_first, solo_other, got[3];
    db_machine *m[3] = {NULL, NULL, NULL}, *alone = NULL;
    int done[3] = {0, 0, 0};
    CASE("solo-first", boot_recorded(first, &alone) && run_to_return(alone) && finish(alone, &solo_first) == 0);
    db_destroy(alone);
    CASE("solo-other", boot_recorded(other, &alone) && run_to_return(alone) && finish(alone, &solo_other) == 0);
    db_destroy(alone);
    CASE("solo-long", solo_first.retired > 7U * 8U && solo_other.retired > 7U * 8U && solo_first.length != 0U);
    CASE("instance-boot", boot_recorded(first, &m[0]) && boot_recorded(first, &m[1]));
    for (uint32_t slice = 0U; slice < 1000000U && !(done[0] && done[2]); ++slice) {
        if (slice == 3U) CASE("instance-third", boot_recorded(other, &m[2]));
        if (slice == 6U) {
            CASE("instance-unfinished", !done[1]);
            db_destroy(m[1]);
            m[1] = NULL;
        }
        for (unsigned i = 0U; i < 3U; ++i) {
            db_run_result result;
            if (m[i] == NULL || done[i]) continue;
            CASE("instance-run", db_run(m[i], 7U, &result) == DB_OK &&
                                     (result.stop == DB_STOP_BUDGET || result.stop == DB_STOP_PROGRAM_RETURN));
            if (result.stop == DB_STOP_PROGRAM_RETURN) {
                CASE("instance-finish", finish(m[i], &got[i]) == 0);
                done[i] = 1;
            }
        }
    }
    CASE("instance-done", done[0] && done[2]);
    CASE("instance-first", got[0].retired == solo_first.retired && got[0].length == solo_first.length &&
                               memcmp(got[0].bytes, solo_first.bytes, solo_first.length) == 0);
    CASE("instance-other", got[2].retired == solo_other.retired && got[2].length == solo_other.length &&
                               memcmp(got[2].bytes, solo_other.bytes, solo_other.length) == 0);
    for (unsigned i = 0U; i < 3U; ++i) db_destroy(m[i]);
    (void)puts("LIFECYCLE second-instance");
    return 0;
}

/* Enter the guest vector in the existing interpreter, with no extra guest code. */
static int gd_call(db_machine *machine, uint32_t function, uint32_t r4, uint32_t r5, uint32_t expected) {
    machine->state.pc = word_at(machine->scene_ram + 0xBCU);
    machine->state.gpr[4] = r4;
    machine->state.gpr[5] = r5;
    machine->state.gpr[6] = 0U;
    machine->state.gpr[7] = function;
    machine->pr = DB_PROGRAM_EXIT;
    db_run_result result;
    return db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && result.stop == DB_STOP_BUDGET &&
           machine->state.gpr[0] == expected;
}

static int gd_lifecycle(const recording *rec, const recording *other, const db_disc_layout *layout,
                        uint8_t *before_ram) {
    db_machine *machine = NULL, *second = NULL;
    counting old_reader = {{rec, FAIL_NONE}, 0U}, new_reader = {{other, FAIL_NONE}, 0U};
    const uint32_t params = DB_SCENE_RAM_BASE + 0x1000U;
    CASE("gd-boot", boot_recorded(rec, &machine));
    db_snapshot prior;
    memcpy(&prior, &machine->state, sizeof(prior));
    CASE("gd-save-ram", ram_copy(machine, before_ram));
    CASE("gd-attach", db_set_sector_reader(machine, counting_read, &old_reader, layout) == DB_OK);
    CASE("gd-attach-unchanged", memcmp(&prior, &machine->state, sizeof(prior)) == 0 &&
                                memcmp(before_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    CASE("gd-queue", gd_call(machine, 3U, 0U, 0U, 0U) && gd_call(machine, 0U, 24U, 0U, 1U));
    machine->scene_ram[0xBCU] = 0U;
    CASE("gd-reset", db_reset(machine) == DB_OK && machine->gd.ready == 0U && machine->gd.outstanding == 0U &&
                     machine->gd.read == counting_read && machine->gd.context == &old_reader &&
                     machine->gd.layout.track_count == layout->track_count &&
                     memcmp(machine->gd.layout.tracks, layout->tracks, layout->track_count * sizeof(layout->tracks[0])) == 0);
    CASE("gd-reset-vectors", memcmp(machine->scene_ram, before_ram, DB_SCENE_RAM_SIZE) == 0);
    CASE("gd-reset-queue", gd_call(machine, 1U, 1U, params, 0U));

    static const uint8_t stub[] = {0x09, 0x00};
    machine->scene_ram[0xB0U] = 0U;
    CASE("gd-reload", db_load(machine, stub, sizeof(stub), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK &&
                      machine->gd.context == &old_reader);
    for (unsigned v = 0U; v < 6U; ++v)
        CASE("gd-reload-vectors", word_at(machine->scene_ram + VECTOR_OFFSETS[v]) ==
                                 (UINT32_C(0xFFFFFF00) | VECTOR_OFFSETS[v]));
    (void)puts("LIFECYCLE gd-reset-load");

    memcpy(&prior, &machine->state, sizeof(prior));
    CASE("gd-save-reload-ram", ram_copy(machine, before_ram));
    CASE("gd-replace", db_set_sector_reader(machine, counting_read, &new_reader, layout) == DB_OK);
    CASE("gd-replace-unchanged", memcmp(&prior, &machine->state, sizeof(prior)) == 0 &&
                                 memcmp(before_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    CASE("gd-replace-failed", db_set_sector_reader(machine, counting_read, &old_reader, NULL) == DB_INVALID_ARGUMENT &&
                             machine->gd.context == &new_reader && memcmp(&prior, &machine->state, sizeof(prior)) == 0 &&
                             memcmp(before_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    const uint32_t words[] = {DBDISC_BOOT_VOLUME_LBA + 150U, 1U, params + 16U, 0U};
    uint8_t *packet = machine->scene_ram + (params - DB_SCENE_RAM_BASE);
    for (unsigned i = 0U; i < 4U; ++i)
        for (unsigned byte = 0U; byte < 4U; ++byte) packet[4U * i + byte] = (uint8_t)(words[i] >> (8U * byte));
    CASE("gd-replace-read", gd_call(machine, 3U, 0U, 0U, 0U) && gd_call(machine, 0U, 16U, params, 1U) &&
                          gd_call(machine, 2U, 0U, 0U, 0U) && gd_call(machine, 1U, 1U, 0U, 2U));
    CASE("gd-context-only", old_reader.calls == 0U && new_reader.calls == 1U);
    CASE("gd-second", boot_recorded(other, &second) && second->gd.read == NULL && second->gd.outstanding == 0U &&
                      gd_call(second, 4U, params, 0U, 0U) && word_at(second->scene_ram + (params - DB_SCENE_RAM_BASE)) == 7U);
    CASE("gd-independent", machine->gd.context == &new_reader && machine->gd.ready == 1U && second->gd.ready == 0U);
    db_destroy(second);
    memcpy(&prior, &machine->state, sizeof(prior));
    CASE("gd-save-detach-ram", ram_copy(machine, before_ram));
    CASE("gd-detach", db_set_sector_reader(machine, NULL, NULL, NULL) == DB_OK && machine->gd.read == NULL &&
                     memcmp(&prior, &machine->state, sizeof(prior)) == 0 &&
                     memcmp(before_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    db_destroy(machine);
    (void)puts("LIFECYCLE gd-replace-detach");
    return 0;
}

typedef struct hosted {
    dbdisc_image *image;
    uint32_t calls;
} hosted;

static db_sector_status hosted_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out, size_t capacity) {
    hosted *host = context;
    ++host->calls;
    return dbdisc_read_sector(host->image, lba, form, out, capacity);
}

/* One guest-time read of the sector at the boot volume LBA through the BIOS vector; the packet is
 * (FAD, count, buffer, 0), the same queue the lifecycle cases use. */
static int guest_read(db_machine *machine, uint8_t *got) {
    const uint32_t params = DB_SCENE_RAM_BASE + 0x1000U;
    const uint32_t words[] = {DBDISC_BOOT_VOLUME_LBA + 150U, 1U, params + 16U, 0U};
    uint8_t *packet = machine->scene_ram + (params - DB_SCENE_RAM_BASE);
    for (unsigned i = 0U; i < 4U; ++i)
        for (unsigned byte = 0U; byte < 4U; ++byte) packet[4U * i + byte] = (uint8_t)(words[i] >> (8U * byte));
    if (!(gd_call(machine, 3U, 0U, 0U, 0U) && gd_call(machine, 0U, 16U, params, 1U) &&
          gd_call(machine, 2U, 0U, 0U, 0U) && gd_call(machine, 1U, 1U, 0U, 2U)))
        return 0;
    memcpy(got, packet + 16U, DB_SECTOR_USER_BYTES);
    return 1;
}

/* The dbdisc_attach contract: arguments, equivalence with dbdisc_boot plus a reader, a host reader that
 * never sees boot reads, and a refusal that attaches nothing. */
static int attach_contract(const char *path, db_machine *reference, db_machine *scratch, uint8_t *reference_ram,
                           uint8_t *ram) {
    dbdisc_image image;
    dbdisc_reason why = DBDISC_NONE;
    db_machine *fresh = NULL, *booted = NULL, *attached = NULL, *hosting = NULL, *small = NULL;
    dbdisc_boot_info info, expected, again;
    uint8_t direct[DB_SECTOR_USER_BYTES], through[DB_SECTOR_USER_BYTES];
    CASE("attach-open", dbdisc_open(path, &image, &why) == DBDISC_OK);
    CASE("attach-fresh", db_create(DB_DISC_PROFILE_ID, &fresh) == DB_OK);
    copy_struct(fresh, reference);
    CASE("attach-fresh-ram", ram_copy(fresh, reference_ram));
    memset(&info, 0, sizeof(info));
    CASE("attach-null-image", dbdisc_attach(NULL, fresh, NULL, NULL, &info) == DBDISC_INVALID_ARGUMENT &&
                                  same_as(fresh, reference, reference_ram, scratch, ram));
    CASE("attach-null-machine", dbdisc_attach(&image, NULL, NULL, NULL, &info) == DBDISC_INVALID_ARGUMENT);
    CASE("attach-null-info", dbdisc_attach(&image, fresh, NULL, NULL, NULL) == DBDISC_INVALID_ARGUMENT &&
                                 same_as(fresh, reference, reference_ram, scratch, ram) && fresh->gd.read == NULL);

    memset(&expected, 0, sizeof(expected));
    CASE("attach-reference", db_create(DB_DISC_PROFILE_ID, &booted) == DB_OK &&
                                 dbdisc_boot(dbdisc_read_sector, &image, booted, &expected) == DBDISC_OK);
    memset(&again, 0, sizeof(again));
    CASE("attach-default", db_create(DB_DISC_PROFILE_ID, &attached) == DB_OK &&
                               dbdisc_attach(&image, attached, NULL, NULL, &again) == DBDISC_OK);
    CASE("attach-info", memcmp(&again, &expected, sizeof(again)) == 0);
    CASE("attach-state", ram_copy(booted, reference_ram) && ram_copy(attached, ram) &&
                             memcmp(&booted->state, &attached->state, sizeof(booted->state)) == 0 &&
                             memcmp(reference_ram, ram, DB_SCENE_RAM_SIZE) == 0);
    CASE("attach-reader", attached->gd.read == dbdisc_read_sector && attached->gd.context == &image &&
                              booted->gd.read == NULL);
    CASE("attach-guest-read", guest_read(attached, through) &&
                                  dbdisc_read_sector(&image, DBDISC_BOOT_VOLUME_LBA, DB_SECTOR_USER_2048, direct,
                                                     sizeof(direct)) == DB_SECTOR_OK &&
                                  memcmp(direct, through, sizeof(direct)) == 0);

    hosted host = {&image, 0U};
    memset(&again, 0, sizeof(again));
    CASE("attach-host", db_create(DB_DISC_PROFILE_ID, &hosting) == DB_OK &&
                            dbdisc_attach(&image, hosting, hosted_read, &host, &again) == DBDISC_OK);
    CASE("attach-host-boot-unseen", host.calls == 0U && memcmp(&again, &expected, sizeof(again)) == 0 &&
                                        hosting->gd.read == hosted_read && hosting->gd.context == &host);
    CASE("attach-host-guest", guest_read(hosting, through) && host.calls == 1U &&
                                  memcmp(direct, through, sizeof(direct)) == 0);

    /* A machine whose profile cannot take the span refuses the load; no reader is left behind. */
    memset(&again, 0, sizeof(again));
    CASE("attach-refuse-create", db_create(DB_PROFILE_ID, &small) == DB_OK);
    copy_struct(small, reference);
    CASE("attach-refused", dbdisc_attach(&image, small, hosted_read, &host, &again) == DBDISC_REFUSED &&
                               again.reason == DBDISC_LOAD_REFUSED);
    copy_struct(small, scratch);
    CASE("attach-refused-same", memcmp(scratch, reference, sizeof(*scratch)) == 0 && small->gd.read == NULL &&
                                    host.calls == 1U);
    db_destroy(small);
    db_destroy(hosting);
    db_destroy(attached);
    db_destroy(booted);
    db_destroy(fresh);
    dbdisc_close(&image);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        (void)fputs("usage: db-disc-boot-state DISC.gdi OTHER.gdi [SKIPPED-UNIT-CASE]\n", stderr);
        return 2;
    }
    if (argc == 4) skipped_case = argv[3];
    static recording rec;
    static db_machine reference, scratch, direct_a, direct_b;
    uint8_t *reference_ram = malloc(DB_SCENE_RAM_SIZE);
    uint8_t *ram = malloc(DB_SCENE_RAM_SIZE);
    uint8_t *direct_ram = malloc(DB_SCENE_RAM_SIZE);
    CASE("alloc", reference_ram != NULL && ram != NULL && direct_ram != NULL);

    dbdisc_image image;
    dbdisc_reason reason = DBDISC_NONE;
    CASE("open", dbdisc_open(argv[1], &image, &reason) == DBDISC_OK);
    db_disc_layout layout;
    CASE("layout", dbdisc_layout(&image, &layout) == DBDISC_OK);
    rec.image = &image;
    db_machine *machine = NULL;
    CASE("create", db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK);
    dbdisc_boot_info info;
    memset(&info, 0, sizeof(info));
    CASE("boot", dbdisc_boot(recording_read, &rec, machine, &info) == DBDISC_OK);
    copy_struct(machine, &reference);
    CASE("ram", ram_copy(machine, reference_ram));

    print_state(machine);
    const uint32_t span_offset = DB_DISC_BOOT_ADDRESS - DB_SCENE_RAM_BASE;
    uint32_t outside = 0U;
    uint32_t inside_vectors = 0U;
    for (uint32_t i = 0U; i < DB_SCENE_RAM_SIZE; ++i) {
        if (reference_ram[i] == 0U || (i >= span_offset && i < span_offset + info.span_length)) continue;
        if (in_vector_word(i)) ++inside_vectors;
        else ++outside;
    }
    CASE("vector-bytes", inside_vectors == 24U);
    for (unsigned i = 0U; i < 6U; ++i) {
        char name[16];
        const uint32_t word = word_at(reference_ram + VECTOR_OFFSETS[i]);
        CASE("vector-word", word == (UINT32_C(0xFFFFFF00) | VECTOR_OFFSETS[i]));
        (void)snprintf(name, sizeof(name), "vector_%02x", (unsigned)VECTOR_OFFSETS[i]);
        state_line(name, word);
    }
    (void)printf("OUTSIDE %" PRIu32 "\n", outside);
    (void)printf("SPAN 0x%08" PRIX32 " %" PRIu32 " ", DB_DISC_BOOT_ADDRESS, info.span_length);
    for (uint32_t i = 0U; i < info.span_length; ++i) (void)printf("%02x", (unsigned)reference_ram[span_offset + i]);
    (void)putchar('\n');

    CASE("direct-load-relation", direct_load(&image, &rec, &info, machine, &direct_a, &direct_b, ram, direct_ram) == 0);

    /* Running to the program return and resetting replays the booted state. */
    db_run_result result;
    CASE("run", db_run(machine, DB_MAX_BUDGET, &result) == DB_OK && result.stop == DB_STOP_PROGRAM_RETURN);
    CASE("ran", machine->state.retired != 0U);
    CASE("reset", db_reset(machine) == DB_OK);
    CASE("reset-same", same_as(machine, &reference, reference_ram, &scratch, ram));
    db_destroy(machine);

    /* With the disc files closed, the recorded sectors alone give the same machine. */
    dbdisc_close(&image);
    const replay whole = {&rec, FAIL_NONE};
    CASE("create-b", db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK);
    dbdisc_boot_info again;
    memset(&again, 0, sizeof(again));
    CASE("boot-callback", dbdisc_boot(replay_read, (void *)&whole, machine, &again) == DBDISC_OK);
    CASE("callback-same", same_as(machine, &reference, reference_ram, &scratch, ram));
    CASE("callback-info", again.span_length == info.span_length && again.file_lba == info.file_lba);

    /* A boot that fails on the first boot-file sector changes nothing. */
    const replay broken = {&rec, info.file_lba};
    dbdisc_boot_info refused;
    memset(&refused, 0, sizeof(refused));
    CASE("refuse-read", dbdisc_boot(replay_read, (void *)&broken, machine, &refused) == DBDISC_REFUSED &&
                            refused.reason == DBDISC_SECTOR_READ);
    CASE("refuse-read-same", same_as(machine, &reference, reference_ram, &scratch, ram));

    /* A boot sector with a wrong hardware id changes nothing. */
    static recording corrupted;
    memcpy(&corrupted, &rec, sizeof(corrupted));
    uint32_t boot_index = MAX_SECTORS;
    for (uint32_t i = 0U; i < corrupted.count; ++i)
        if (corrupted.lba[i] == DBDISC_BOOT_VOLUME_LBA) boot_index = i;
    CASE("boot-sector-recorded", boot_index < MAX_SECTORS);
    corrupted.data[boot_index][15] ^= 0x01U;
    const replay bad_id = {&corrupted, FAIL_NONE};
    memset(&refused, 0, sizeof(refused));
    CASE("refuse-id", dbdisc_boot(replay_read, (void *)&bad_id, machine, &refused) == DBDISC_REFUSED &&
                          refused.reason == DBDISC_BAD_HARDWARE_ID);
    CASE("refuse-id-same", same_as(machine, &reference, reference_ram, &scratch, ram));
    CASE("matrix-fresh", matrix("fresh", machine, &rec, &info, &reference, reference_ram, &scratch, ram) == 0);

    /* The same matrix on a machine that has run to the program return. */
    CASE("run-again", db_run(machine, DB_MAX_BUDGET, &result) == DB_OK && result.stop == DB_STOP_PROGRAM_RETURN);
    copy_struct(machine, &reference);
    CASE("ram-run", ram_copy(machine, reference_ram));
    CASE("matrix-run", matrix("run", machine, &rec, &info, &reference, reference_ram, &scratch, ram) == 0);
    db_destroy(machine);

    /* A non-zero GDI file offset is refused by name, and a zero offset on the same line is accepted. */
    {
        dbdisc_gdi parsed;
        dbdisc_reason why = DBDISC_NONE;
        static const char zero[] = "1\n1 0 4 2048 t.bin 0\n";
        static const char shifted[] = "1\n1 0 4 2048 t.bin 2048\n";
        CASE("offset-zero", dbdisc_parse_gdi(zero, sizeof(zero) - 1U, &parsed, &why) == DBDISC_OK);
        CASE("offset-refused", dbdisc_parse_gdi(shifted, sizeof(shifted) - 1U, &parsed, &why) == DBDISC_REFUSED &&
                                   why == DBDISC_FILE_OFFSET &&
                                   strcmp(dbdisc_reason_name(why), "file_offset") == 0);
    }

    /* The boot-file size limit: the largest even and odd sizes boot with a span of exactly the image
     * maximum, and one byte more is refused by name. */
    {
        const uint32_t limit = DB_DISC_IMAGE_MAX - DB_DISC_BOOT_BYTES;
        dbdisc_boot_info edge;
        CASE("limit-even", synthetic_boot(limit, &edge) == DBDISC_OK && edge.file_size == limit &&
                               edge.span_length == DB_DISC_IMAGE_MAX);
        CASE("limit-odd", synthetic_boot(limit - 1U, &edge) == DBDISC_OK && edge.file_size == limit - 1U &&
                              edge.span_length == DB_DISC_IMAGE_MAX);
        CASE("limit-over", synthetic_boot(limit + 1U, &edge) == DBDISC_REFUSED &&
                               edge.reason == DBDISC_BOOT_FILE_TOO_LARGE);
    }

    /* The lifecycle cases; the second disc is recorded once, then used in memory and from its files. */
    {
        static recording other;
        dbdisc_image second;
        db_machine *scratch_machine = NULL;
        dbdisc_boot_info second_info;
        CASE("other-open", dbdisc_open(argv[2], &second, &reason) == DBDISC_OK);
        other.image = &second;
        CASE("other-record", db_create(DB_DISC_PROFILE_ID, &scratch_machine) == DB_OK &&
                                 dbdisc_boot(recording_read, &other, scratch_machine, &second_info) == DBDISC_OK);
        db_destroy(scratch_machine);
        dbdisc_close(&second);
        CASE("lifecycle-close", reset_after_close(&rec, &reference, &scratch, reference_ram, ram) == 0);
        CASE("lifecycle-replace", replace_disc(argv[1], argv[2], &reference, &scratch, reference_ram, ram) == 0);
        CASE("lifecycle-refused", refused_replace(argv[1], &other, &reference, &scratch, reference_ram, ram) == 0);
        CASE("lifecycle-instances", second_instance(&rec, &other) == 0);
        if (argc == 3)
            CASE("gd-lifecycle", gd_lifecycle(&rec, &other, &layout, ram) == 0);
    }
    CASE("attach-contract", attach_contract(argv[1], &reference, &scratch, reference_ram, ram) == 0);
    free(reference_ram);
    free(ram);
    free(direct_ram);
    (void)printf("PASS: disc_boot_state reset=same callback=same refusals=2 matrix=2x%u\n", (unsigned)(M_ROWS + 1U));
    return 0;
}
