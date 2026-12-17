/* Headless disc boot: opens a GDI (or a plain ISO or raw image at an explicit base LBA), boots it under the disc profile, runs the guest once and
 * prints exactly one JSON line. Exit codes follow db-outside-run: 0 returned, 3 refused,
 * 4 guest stop (including budget exhaustion), 5 harness failure. The input path is never
 * printed and guest bytes are printed only as hex. */
#include "dreamblast_disc.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Every stop by name; the assertion ties the table to the enum so a new stop cannot be left unnamed. */
static const char *const STOP_NAMES[] = {"budget", "unsupported_opcode", "fetch_fault", "store_fault", "load_fault",
                                         "illegal_slot", "maple_fault", "aica_fault", "program_return", "serial_full",
                                         "bios_vector"};
_Static_assert(sizeof(STOP_NAMES) / sizeof(STOP_NAMES[0]) == (size_t)DB_STOP_BIOS_VECTOR + 1U,
               "one name per stop value");

/* The logging reader: forwards to the disc reader and keeps the first 64 requests (lba, form, status). */
#define READ_LOG_MAX 64U
typedef struct read_log {
    dbdisc_image *image;
    uint32_t count;
    struct { uint32_t lba, form, status; } entry[READ_LOG_MAX];
} read_log;

static db_sector_status logging_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out, size_t capacity) {
    read_log *log = context;
    const db_sector_status status = dbdisc_read_sector(log->image, lba, form, out, capacity);
    if (log->count < READ_LOG_MAX) {
        log->entry[log->count].lba = lba;
        log->entry[log->count].form = (uint32_t)form;
        log->entry[log->count].status = (uint32_t)status;
    }
    ++log->count;
    return status;
}

static void serial_json(db_machine *machine) {
    uint8_t serial[DB_SERIAL_CAPACITY];
    db_serial_snapshot drained;
    (void)fputs(",\"serial_hex\":\"", stdout);
    if (db_drain_serial(machine, serial, sizeof(serial), &drained) == DB_OK)
        for (uint32_t i = 0U; i < drained.copied; ++i) printf("%02x", (unsigned)serial[i]);
    (void)fputc('"', stdout);
}

static int number(const char *text, uint32_t *out) {
    if (text == NULL || text[0] < '0' || text[0] > '9') return 0;
    char *end = NULL;
    errno = 0;
    const unsigned long long value = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

static void head(const char *status, const char *stage) {
    printf("{\"schema\":1,\"status\":\"%s\",\"stage\":\"%s\",\"profile\":\"%s\",\"api_revision\":%" PRIu32
           ",\"build_identity\":\"%s\"",
           status, stage, DB_DISC_PROFILE_ID, DB_API_REVISION, db_build_identity());
}

static int refused(const char *stage, dbdisc_reason reason) {
    head("refused", stage);
    printf(",\"reason\":\"%s\"}\n", dbdisc_reason_name(reason));
    return 3;
}

static int harness(const char *stage) {
    head("harness-failure", stage);
    puts("}");
    return 5;
}

/* Decimal digits only, at most ten, at most the 32-bit maximum; a leading zero is plain decimal. */
static int decimal(const char *text, uint32_t *out) {
    uint64_t value = 0U;
    size_t length = strlen(text);
    if (length == 0U || length > 10U) return 0;
    for (size_t i = 0U; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') return 0;
        value = value * 10U + (uint64_t)(text[i] - '0');
    }
    if (value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

int main(int argc, char **argv) {
    const char *path = NULL;
    uint32_t budget = DB_MAX_BUDGET, base = 0U, sector_size = 0U;
    unsigned seen = 0U;
    for (int i = 1; i < argc; i += 2) {
        unsigned flag = 0U;
        if (i + 1 >= argc) return refused("arguments", DBDISC_ARGUMENTS);
        if (strcmp(argv[i], "--disc") == 0) { flag = 1U; path = argv[i + 1]; }
        else if (strcmp(argv[i], "--budget") == 0) {
            flag = 2U;
            if (!number(argv[i + 1], &budget) || budget == 0U || budget > DB_MAX_BUDGET)
                return refused("arguments", DBDISC_ARGUMENTS);
        } else if (strcmp(argv[i], "--iso") == 0) { flag = 4U; path = argv[i + 1]; sector_size = 2048U; }
        else if (strcmp(argv[i], "--raw") == 0) { flag = 8U; path = argv[i + 1]; sector_size = 2352U; }
        else if (strcmp(argv[i], "--base-lba") == 0) {
            flag = 16U;
            if (!decimal(argv[i + 1], &base)) return refused("arguments", DBDISC_ARGUMENTS);
        } else return refused("arguments", DBDISC_ARGUMENTS);
        if ((seen & flag) != 0U) return refused("arguments", DBDISC_ARGUMENTS);
        seen |= flag;
    }
    const unsigned sources = seen & 13U;
    if (sources == 0U || (sources & (sources - 1U)) != 0U || ((seen & 16U) != 0U && (seen & 1U) != 0U)) {
        fputs("usage: dreamblast-disc-boot (--disc PATH | --iso PATH --base-lba N | --raw PATH --base-lba N) [--budget N]\n", stderr);
        return refused("arguments", DBDISC_ARGUMENTS);
    }
    if ((sources & 12U) != 0U && (seen & 16U) == 0U) return refused("arguments", DBDISC_BASE_LBA_MISSING);
    dbdisc_image image;
    dbdisc_reason reason = DBDISC_NONE;
    const dbdisc_status opened = sector_size == 0U ? dbdisc_open(path, &image, &reason)
                                                  : dbdisc_open_image(path, base, sector_size, &image, &reason);
    if (opened == DBDISC_REFUSED) return refused("open", reason);
    if (opened != DBDISC_OK) return harness("open");
    int code = 5;
    db_machine *machine = NULL;
    if (db_create(DB_DISC_PROFILE_ID, &machine) != DB_OK) { dbdisc_close(&image); return harness("create"); }
    dbdisc_boot_info info;
    memset(&info, 0, sizeof(info));
    const dbdisc_status booted = dbdisc_boot(dbdisc_read_sector, &image, machine, &info);
    if (booted == DBDISC_REFUSED) code = refused("boot", info.reason);
    else if (booted != DBDISC_OK) code = harness("boot");
    else {
        db_run_result result;
        db_snapshot snapshot;
        static read_log log;
        db_disc_layout layout;
        log.image = &image;
        log.count = 0U;
        if (dbdisc_layout(&image, &layout) != DBDISC_OK ||
            db_set_sector_reader(machine, logging_read, &log, &layout) != DB_OK) code = harness("attach");
        else if (db_run(machine, budget, &result) != DB_OK || db_inspect(machine, &snapshot) != DB_OK) code = harness("run");
        else if (result.stop != DB_STOP_PROGRAM_RETURN) {
            head("guest-stop", "run");
            printf(",\"stop\":%d,\"stop_name\":\"%s\",\"retired\":%" PRIu32 ",\"fault_address\":%" PRIu32
                   ",\"opcode\":%u,\"pc\":%" PRIu32 ",\"r4\":%" PRIu32 ",\"r5\":%" PRIu32 ",\"r6\":%" PRIu32
                   ",\"r7\":%" PRIu32,
                   (int)result.stop, STOP_NAMES[result.stop], result.retired, result.fault_address, (unsigned)result.opcode,
                   result.pc, snapshot.gpr[4], snapshot.gpr[5], snapshot.gpr[6], snapshot.gpr[7]);
            serial_json(machine);
            puts("}");
            code = 4;
        } else {
            head("returned", "run");
            printf(",\"stop\":%d,\"retired\":%" PRIu64, (int)result.stop, result.cumulative_retired);
            serial_json(machine);
            printf(",\"read_count\":%" PRIu32 ",\"reads\":[", log.count);
            for (uint32_t i = 0U; i < log.count && i < READ_LOG_MAX; ++i)
                printf("%s{\"lba\":%" PRIu32 ",\"form\":%" PRIu32 ",\"status\":%" PRIu32 "}", i == 0U ? "" : ",",
                       log.entry[i].lba, log.entry[i].form, log.entry[i].status);
            puts("]}");
            code = 0;
        }
    }
    db_destroy(machine);
    dbdisc_close(&image);
    return code;
}
