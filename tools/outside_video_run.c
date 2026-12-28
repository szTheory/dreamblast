#include "dreamblast/dreamblast.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Loads one image into a named profile through the public API, runs it in
 * bounded slices until it stops or the retired cap is reached, copies the video
 * memory window into a file, restarts the same machine with db_reset, repeats
 * the run and the dump, and prints exactly one JSON line with both stops.
 * Exit codes: 0 both runs ended with some stop, 3 refused argument, file,
 * create, load or read, 5 harness failure (the cap was reached). */
#define IMAGE_CAP UINT32_C(65536)
static uint8_t image[IMAGE_CAP];
static uint8_t window[DB_FRAME_MAX_BYTES];
static const char *const stop_names[] = {"budget", "unsupported-opcode", "fetch-fault", "store-fault",
                                         "load-fault", "illegal-slot", "maple-fault", "aica-fault",
                                         "program-return", "serial-full", "bios-vector", "bl1-exception"};
_Static_assert(sizeof(stop_names) / sizeof(stop_names[0]) == (size_t)DB_STOP_BL1_EXCEPTION + 1U,
               "stop_names has one entry for every stop code");
static const char *stop_name(db_stop stop) {
    return (unsigned)stop < sizeof(stop_names) / sizeof(stop_names[0]) ? stop_names[stop] : "unknown";
}
static int number(const char *text, uint32_t *out) {
    if (text == NULL || text[0] < '0' || text[0] > '9') return 0;
    char *end = NULL; errno = 0;
    const unsigned long long value = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > UINT32_MAX) return 0;
    *out = (uint32_t)value; return 1;
}
static void json_string(const char *s) {
    putchar('"');
    for (; *s != '\0'; ++s) {
        const unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { putchar('\\'); putchar((int)c); }
        else if (c < 32U) printf("\\u%04x", (unsigned)c);
        else putchar((int)c);
    }
    putchar('"');
}
static int failure(const char *profile, const char *stage, int code) {
    fputs("{\"profile\":", stdout); json_string(profile != NULL ? profile : "");
    printf(",\"status\":\"refused\",\"stage\":\"%s\"}\n", stage);
    return code;
}
/* Runs until a stop other than budget; 1 on a stop, 0 on a refused call, -1 when the cap was reached. */
static int run_to_stop(db_machine *machine, uint32_t cap, db_run_result *last) {
    uint64_t total = 0U;
    for (;;) {
        if (total >= cap) return -1;
        uint32_t slice = DB_MAX_BUDGET;
        if (cap - total < slice) slice = (uint32_t)(cap - total);
        if (db_run(machine, slice, last) != DB_OK) return 0;
        total += last->retired;
        if (last->stop != DB_STOP_BUDGET) return 1;
    }
}
static int dump(const db_machine *machine, const char *path) {
    if (db_read_memory(machine, DB_SCENE_VRAM_BASE, window, DB_FRAME_MAX_BYTES) != DB_OK) return 0;
    FILE *file = fopen(path, "wb");
    if (file == NULL) return 0;
    const size_t written = fwrite(window, 1U, DB_FRAME_MAX_BYTES, file);
    return fclose(file) == 0 && written == DB_FRAME_MAX_BYTES;
}
static void report(const db_run_result *r) {
    printf("\"stop\":\"%s\",\"fault_address\":%" PRIu32 ",\"pc\":%" PRIu32 ",\"opcode\":%" PRIu16
           ",\"retired\":%" PRIu64, stop_name(r->stop), r->fault_address, r->pc, r->opcode, r->cumulative_retired);
}
int main(int argc, char **argv) {
    const char *profile = NULL, *path = NULL, *out_first = NULL, *out_reset = NULL;
    uint32_t size = 0U, load = 0U, entry = 0U, cap = 0U;
    unsigned seen = 0U;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) return failure(profile, "arguments", 3);
        unsigned flag = 0U;
        if (strcmp(argv[i], "--profile") == 0) { flag = 1U; profile = argv[i + 1]; }
        else if (strcmp(argv[i], "--image") == 0) { flag = 2U; path = argv[i + 1]; }
        else if (strcmp(argv[i], "--size") == 0) { flag = 4U; if (!number(argv[i + 1], &size) || size < 1U || size > IMAGE_CAP) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--load") == 0) { flag = 8U; if (!number(argv[i + 1], &load)) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--entry") == 0) { flag = 16U; if (!number(argv[i + 1], &entry)) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--cap") == 0) { flag = 32U; if (!number(argv[i + 1], &cap) || cap < 1U) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--vram-out") == 0) { flag = 64U; out_first = argv[i + 1]; }
        else if (strcmp(argv[i], "--vram-reset-out") == 0) { flag = 128U; out_reset = argv[i + 1]; }
        else return failure(profile, "arguments", 3);
        if ((seen & flag) != 0U) return failure(profile, "arguments", 3);
        seen |= flag;
    }
    if (seen != 255U) {
        fputs("usage: db-outside-video-run --profile ID --image PATH --size N --load ADDR --entry ADDR --cap N --vram-out PATH --vram-reset-out PATH\n", stderr);
        return failure(profile, "arguments", 3);
    }
    FILE *file = fopen(path, "rb");
    if (file == NULL) return failure(profile, "file", 3);
    const size_t length = fread(image, 1U, (size_t)size, file);
    uint8_t probe;
    const size_t extra = length == (size_t)size ? fread(&probe, 1U, 1U, file) : 0U;
    const int read_failed = ferror(file); const int at_end = feof(file);
    const int close_failed = fclose(file);
    if (read_failed || close_failed || length != (size_t)size || extra != 0U || !at_end) return failure(profile, "file", 3);
    db_machine *machine = NULL;
    if (db_create(profile, &machine) != DB_OK) return failure(profile, "create", 3);
    if (db_load(machine, image, (size_t)size, load, entry) != DB_OK) { db_destroy(machine); return failure(profile, "load", 3); }
    db_run_result first, again;
    memset(&first, 0, sizeof first); memset(&again, 0, sizeof again);
    int state = run_to_stop(machine, cap, &first);
    if (state == 0) { db_destroy(machine); return failure(profile, "run", 3); }
    if (state < 0) { db_destroy(machine); return failure(profile, "cap", 5); }
    if (!dump(machine, out_first)) { db_destroy(machine); return failure(profile, "read", 3); }
    if (db_reset(machine) != DB_OK) { db_destroy(machine); return failure(profile, "reset", 3); }
    state = run_to_stop(machine, cap, &again);
    if (state == 0) { db_destroy(machine); return failure(profile, "run", 3); }
    if (state < 0) { db_destroy(machine); return failure(profile, "cap", 5); }
    if (!dump(machine, out_reset)) { db_destroy(machine); return failure(profile, "read", 3); }
    fputs("{\"profile\":", stdout); json_string(profile);
    fputs(",\"status\":\"stopped\",", stdout); report(&first);
    fputs(",\"reset\":{", stdout); report(&again);
    fputs("}}\n", stdout);
    db_destroy(machine);
    return 0;
}
