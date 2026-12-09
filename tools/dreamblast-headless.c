#include "dreamblast/dreamblast.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
static int failure(const char *status, const char *stage, int code) {
    printf("{\"schema\":1,\"status\":\"%s\",\"stage\":\"%s\",\"profile\":\"%s\",\"api_revision\":%" PRIu32 ",\"build_identity\":\"%s\"}\n", status, stage, DB_PROFILE_ID, DB_API_REVISION, db_build_identity());
    return code;
}
int main(int argc, char **argv) {
    const char *path = NULL; uint32_t expected = 0U, budget = 0U;
    unsigned seen = 0U;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) return failure("refused", "arguments", 3);
        unsigned flag = 0U;
        if (strcmp(argv[i], "--fixture") == 0) { flag = 1U; path = argv[i + 1]; }
        else if (strcmp(argv[i], "--expect") == 0) { flag = 2U; if (!number(argv[i + 1], &expected)) return failure("refused", "arguments", 3); }
        else if (strcmp(argv[i], "--budget") == 0) { flag = 4U; if (!number(argv[i + 1], &budget)) return failure("refused", "arguments", 3); }
        else return failure("refused", "arguments", 3);
        if ((seen & flag) != 0U) return failure("refused", "arguments", 3);
        seen |= flag;
    }
    if (seen != 7U) { fputs("usage: dreamblast-headless --fixture PATH --expect U32 --budget N\n", stderr); return failure("refused", "arguments", 3); }
    FILE *file = fopen(path, "rb");
    if (file == NULL) return failure("refused", "file", 3);
    uint8_t bytes[DB_RAM_SIZE + 1U];
    const size_t length = fread(bytes, 1U, sizeof(bytes), file);
    const int read_failed = ferror(file); const int close_failed = fclose(file);
    if (read_failed || close_failed || length > DB_RAM_SIZE) return failure("refused", "file", 3);
    db_machine *m = NULL;
    if (db_create(DB_PROFILE_ID, &m) != DB_OK) return failure("harness-failure", "create", 5);
    if (db_load(m, bytes, length, DB_RAM_BASE, DB_RAM_BASE) != DB_OK) { db_destroy(m); return failure("refused", "load", 3); }
    db_run_result result;
    if (db_run(m, budget, &result) != DB_OK) { db_destroy(m); return failure("refused", "run", 3); }
    db_snapshot snapshot;
    if (db_inspect(m, &snapshot) != DB_OK) { db_destroy(m); return failure("harness-failure", "inspect", 5); }
    uint8_t mailbox[4];
    if (db_read_memory(m, DB_MAILBOX, mailbox, sizeof(mailbox)) != DB_OK) { db_destroy(m); return failure("harness-failure", "read", 5); }
    const uint32_t value = (uint32_t)mailbox[0] | ((uint32_t)mailbox[1] << 8U) |
        ((uint32_t)mailbox[2] << 16U) | ((uint32_t)mailbox[3] << 24U);
    const char *status = result.stop != DB_STOP_BUDGET ? "guest-stop" : value == expected ? "match" : "mismatch";
    printf("{\"schema\":1,\"status\":\"%s\",\"profile\":\"%s\",\"api_revision\":%" PRIu32 ",\"build_identity\":\"%s\",\"work_unit\":\"retired-instruction\",\"requested\":%" PRIu32 ",\"fixture\":", status, DB_PROFILE_ID, DB_API_REVISION, db_build_identity(), budget); json_string(path);
    printf(",\"expected_source\":\"host-argument\",\"expected\":%" PRIu32 ",\"mailbox\":%" PRIu32
           ",\"pc\":%" PRIu32 ",\"retired\":%" PRIu32 ",\"cumulative_retired\":%" PRIu64
           ",\"r3\":%" PRIu32 ",\"fault_address\":%" PRIu32 ",\"opcode\":%" PRIu16 ",\"pending_branch\":%" PRIu32 ",\"branch_target\":%" PRIu32 ",\"stop\":%d}\n", expected, value, result.pc, result.retired,
           result.cumulative_retired, snapshot.gpr[3], result.fault_address, result.opcode, snapshot.pending_branch, snapshot.branch_target, (int)result.stop);
    db_destroy(m);
    if (result.stop != DB_STOP_BUDGET) return 4;
    return value == expected ? 0 : 2;
}
