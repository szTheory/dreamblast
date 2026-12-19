/* Opens, and when that works boots, many generated discs in one process and reports what happened to
 * each. It holds no expected values; tests/test_disc_boot.py compares the lines with its case table.
 *
 * Usage: db-disc-reasons CASE...   where CASE is gdi:PATH, iso:PATH:BASE or raw:PATH:BASE
 * (BASE is decimal and is split at the last colon). One line per case, in order:
 *   C INDEX STAGE REASON STATE
 * STAGE is open, boot or harness. REASON is a stable reason name, or ok. STATE is intact or CHANGED for a
 * refusal (an open leaves the sentinel-filled image unchanged; a boot leaves the machine snapshot and a
 * window of RAM at the boot address unchanged) and - for a success. A harness failure exits 5. */
#include "dreamblast_disc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SENTINEL 0xEEU
#define WINDOW 262144U

static int number(const char *text, uint32_t *out) {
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

static int same_snapshot(const db_snapshot *a, const db_snapshot *b) {
    return memcmp(a->gpr, b->gpr, sizeof(a->gpr)) == 0 && a->pc == b->pc && a->loaded == b->loaded &&
           a->retired == b->retired && a->pending_branch == b->pending_branch &&
           a->branch_target == b->branch_target && a->t == b->t;
}

static int harness(const char *what) {
    (void)printf("C 0 harness %s -\n", what);
    return 5;
}

int main(int argc, char **argv) {
    uint8_t *before = malloc(WINDOW), *after = malloc(WINDOW);
    if (before == NULL || after == NULL) return harness("alloc");
    db_machine *machine = NULL;
    for (int index = 1; index < argc; ++index) {
        const char *spec = argv[index];
        const int number_of_case = index - 1;
        dbdisc_image image, untouched;
        memset(&image, (int)SENTINEL, sizeof(image));
        memset(&untouched, (int)SENTINEL, sizeof(untouched));
        dbdisc_reason reason = DBDISC_NONE;
        dbdisc_status opened;
        if (strncmp(spec, "gdi:", 4U) == 0) {
            opened = dbdisc_open(spec + 4, &image, &reason);
        } else if (strncmp(spec, "iso:", 4U) == 0 || strncmp(spec, "raw:", 4U) == 0) {
            const char *last = strrchr(spec + 4, ':');
            uint32_t base = 0U;
            if (last == NULL || !number(last + 1, &base)) return harness("case");
            char path[4096];
            const size_t length = (size_t)(last - (spec + 4));
            if (length >= sizeof(path)) return harness("case");
            memcpy(path, spec + 4, length);
            path[length] = '\0';
            opened = dbdisc_open_image(path, base, spec[0] == 'i' ? 2048U : 2352U, &image, &reason);
        } else {
            return harness("case");
        }
        if (opened == DBDISC_REFUSED) {
            (void)printf("C %d open %s %s\n", number_of_case, dbdisc_reason_name(reason),
                         memcmp(&image, &untouched, sizeof(image)) == 0 ? "intact" : "CHANGED");
            continue;
        }
        if (opened != DBDISC_OK) return harness("open");
        if (machine == NULL && db_create(DB_DISC_PROFILE_ID, &machine) != DB_OK) return harness("create");
        db_snapshot first, second;
        if (db_inspect(machine, &first) != DB_OK ||
            db_read_memory(machine, DB_DISC_BOOT_ADDRESS, before, WINDOW) != DB_OK)
            return harness("snapshot");
        dbdisc_boot_info info;
        memset(&info, 0, sizeof(info));
        const dbdisc_status booted = dbdisc_boot(dbdisc_read_sector, &image, machine, &info);
        if (booted == DBDISC_OK) {
            (void)printf("C %d boot ok -\n", number_of_case);
            db_destroy(machine);
            machine = NULL;
        } else {
            if (db_inspect(machine, &second) != DB_OK ||
                db_read_memory(machine, DB_DISC_BOOT_ADDRESS, after, WINDOW) != DB_OK)
                return harness("snapshot");
            (void)printf("C %d boot %s %s\n", number_of_case, dbdisc_reason_name(info.reason),
                         same_snapshot(&first, &second) && memcmp(before, after, WINDOW) == 0 ? "intact" : "CHANGED");
        }
        dbdisc_close(&image);
    }
    if (machine != NULL) db_destroy(machine);
    free(before);
    free(after);
    return 0;
}
