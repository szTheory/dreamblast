#include "dreamblast/dreamblast.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Loads one image into a named profile through the public API, runs a single
 * bounded budget and prints exactly one JSON line. The line also carries the
 * drained serial bytes as lowercase hex, the offsets and the bit rate register
 * ("unsupported" when the profile has no serial capture). With --then N one
 * further run of N follows the first and its stop and retired count are added.
 * With --mode sweep, reset or interleave the process instead runs that
 * determinism check inside one process (budget is the whole-run total, split
 * the mid-point of reset), prints one summary line and exits 0, or names the
 * first difference from a whole run and exits 4.
 * Exit codes: 0 budget reached, 4 any other stop, 3 refused argument, file,
 * create, load or run, 5 harness failure. The exit code describes the first run
 * only. */
#define SERIAL_BUFFER 4096U
#define IMAGE_CAP UINT32_C(65536)
#define SWEEP_MAX_BUDGET 4096U
#define INTERLEAVE_GUARD_LIMIT(budget, reset_b) \
    (((((uint64_t)(budget) + 4U) / 5U) * ((reset_b) ? 2U : 1U)) + 1U)
_Static_assert(INTERLEAVE_GUARD_LIMIT(DB_MAX_BUDGET, 1) >=
               2U * (((uint64_t)DB_MAX_BUDGET + 4U) / 5U),
               "interleave guard must cover DB_MAX_BUDGET with one reset");
static int number(const char *text, uint32_t *out) {
    if (text == NULL || text[0] < '0' || text[0] > '9') return 0;
    char *end = NULL; errno = 0;
    const unsigned long long value = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > UINT32_MAX) return 0;
    *out = (uint32_t)value; return 1;
}
typedef struct { uint8_t bytes[SERIAL_BUFFER]; uint32_t count; uint64_t end; int ok; uint32_t bit_rate_register; } capture;
typedef struct { db_snapshot snap; capture out; } final_state;
typedef struct { const char *profile; const uint8_t *bytes; size_t size; uint32_t load, entry, budget, split; } job;
static db_machine *make(const job *j) {
    db_machine *machine = NULL;
    if (db_create(j->profile, &machine) != DB_OK) return NULL;
    if (db_load(machine, j->bytes, j->size, j->load, j->entry) != DB_OK) { db_destroy(machine); return NULL; }
    return machine;
}
/* Drains at most cap bytes, appending them; offsets have to continue from the bytes already held. */
static void take(db_machine *machine, uint32_t cap, capture *c) {
    db_serial_snapshot s;
    if (cap > SERIAL_BUFFER - c->count) cap = SERIAL_BUFFER - c->count;
    if (db_drain_serial(machine, c->bytes + c->count, cap, &s) != DB_OK || s.start_offset != c->count
        || s.copied > cap || s.end_offset != (uint64_t)c->count + s.copied + s.pending) { c->ok = 0; return; }
    c->count += s.copied; c->end = s.end_offset; c->bit_rate_register = s.bit_rate_register;
}
static int step(db_machine *machine, uint32_t n, db_stop want) {
    db_run_result r;
    return db_run(machine, n, &r) == DB_OK && r.stop == want && (want != DB_STOP_BUDGET || r.retired == n);
}
static int finish(db_machine *machine, capture *c, final_state *f) {
    take(machine, SERIAL_BUFFER, c);
    f->out = *c;
    return c->ok && c->end == c->count && db_inspect(machine, &f->snap) == DB_OK;
}
static const char *differs(const final_state *a, const final_state *b) {
    if (a->snap.pc != b->snap.pc) return "pc";
    if (a->snap.retired != b->snap.retired) return "retired";
    if (a->snap.pending_branch != b->snap.pending_branch || a->snap.branch_target != b->snap.branch_target) return "pending_branch";
    if (a->snap.t != b->snap.t) return "t";
    if (memcmp(a->snap.gpr, b->snap.gpr, sizeof a->snap.gpr) != 0) return "registers";
    if (a->out.count != b->out.count || a->out.end != b->out.end) return "offsets";
    if (memcmp(a->out.bytes, b->out.bytes, a->out.count) != 0) return "bytes";
    if (a->out.bit_rate_register != b->out.bit_rate_register) return "bit_rate_register";
    return NULL;
}
static int refuse_mode(const char *mode, uint32_t k, uint32_t drain, const char *field) {
    printf("MISMATCH mode=%s k=%" PRIu32 " drain=%" PRIu32 " field=%s\n", mode, k, drain, field);
    return 4;
}
static int reference(const job *j, final_state *whole) {
    capture c = {{0}, 0U, 0U, 1, 0U};
    db_machine *machine = make(j);
    if (machine == NULL) return 0;
    const int good = step(machine, j->budget, DB_STOP_BUDGET) && finish(machine, &c, whole);
    db_destroy(machine);
    return good;
}
static int mode_sweep(const job *j) {
    static final_state whole, split;
    if (!reference(j, &whole)) return refuse_mode("sweep", 0U, 0U, "reference");
    static const uint32_t policies[] = {0U, 1U, 15U};
    for (uint32_t k = 0U; k <= j->budget; ++k) {
        for (unsigned p = 0U; p < 3U; ++p) {
            capture c = {{0}, 0U, 0U, 1, 0U};
            db_machine *machine = make(j);
            if (machine == NULL) return refuse_mode("sweep", k, policies[p], "create");
            if (!step(machine, k, DB_STOP_BUDGET)) { db_destroy(machine); return refuse_mode("sweep", k, policies[p], "first_call"); }
            if (policies[p] != 0U) take(machine, policies[p], &c);
            const int good = step(machine, j->budget - k, DB_STOP_BUDGET) && finish(machine, &c, &split);
            db_destroy(machine);
            if (!good) return refuse_mode("sweep", k, policies[p], "second_call");
            const char *field = differs(&whole, &split);
            if (field != NULL) return refuse_mode("sweep", k, policies[p], field);
        }
    }
    printf("SWEEP splits=%" PRIu32 " drains=0,1,15 identical\n", j->budget + 1U);
    return 0;
}
static int reset_case(const job *j, const final_state *whole, int drain_first, db_machine *machine) {
    static final_state again;
    capture c = {{0}, 0U, 0U, 1, 0U}, mid = {{0}, 0U, 0U, 1, 0U};
    db_serial_snapshot q;
    if (!step(machine, j->split, DB_STOP_BUDGET)) return 1;
    if (db_drain_serial(machine, NULL, 0U, &q) != DB_OK || q.pending == 0U || q.pending >= whole->out.count) return 2;
    if (drain_first) { take(machine, SERIAL_BUFFER, &mid); if (!mid.ok || mid.count != q.pending) return 3; }
    if (db_reset(machine) != DB_OK) return 4;
    if (db_drain_serial(machine, NULL, 0U, &q) != DB_OK || q.pending != 0U || q.start_offset != 0U || q.end_offset != 0U
        || q.bit_rate_register != 0U) return 5;
    if (!step(machine, j->budget, DB_STOP_BUDGET) || !finish(machine, &c, &again)) return 6;
    return differs(whole, &again) != NULL ? 7 : 0;
}
static int mode_reset(const job *j) {
    static final_state whole;
    static const char *const fields[] = {"ok", "first_call", "mid_output", "mid_drain", "reset", "reset_buffer", "rerun", "differs"};
    if (!reference(j, &whole)) return refuse_mode("reset", 0U, 0U, "reference");
    final_state changed_rate = whole;
    changed_rate.out.bit_rate_register ^= 1U;
    if (strcmp(differs(&whole, &changed_rate), "bit_rate_register") != 0)
        return refuse_mode("reset", j->split, 0U, "rate_compare");
    for (uint32_t drain_first = 0U; drain_first < 2U; ++drain_first) {
        db_machine *machine = make(j);
        if (machine == NULL) return refuse_mode("reset", j->split, drain_first, "create");
        int code = reset_case(j, &whole, (int)drain_first, machine);
        if (code == 0) { /* a second reset after the finished run restarts cleanly too */
            static final_state again; capture c = {{0}, 0U, 0U, 1, 0U};
            if (db_reset(machine) != DB_OK || !step(machine, j->budget, DB_STOP_BUDGET) || !finish(machine, &c, &again)) code = 6;
            else if (differs(&whole, &again) != NULL) code = 7;
        }
        db_destroy(machine);
        if (code != 0) return refuse_mode("reset", j->split, drain_first, fields[code]);
    }
    puts("RESET mid-output identical");
    return 0;
}
static int interleave_case(const job *j, const final_state *whole, int reset_b, const char **field) {
    static final_state fa, fb;
    capture ca = {{0}, 0U, 0U, 1, 0U}, cb = {{0}, 0U, 0U, 1, 0U};
    db_machine *a = make(j), *b = make(j);
    uint32_t done_a = 0U, done_b = 0U;
    /* B advances by at least five per pass. One optional reset can require a second budget. */
    const uint64_t guard_limit = INTERLEAVE_GUARD_LIMIT(j->budget, reset_b);
    uint64_t guard = 0U;
    int did_reset = 0, good = a != NULL && b != NULL;
    *field = "create";
    while (good && (done_a < j->budget || done_b < j->budget) && guard < guard_limit) {
        ++guard;
        uint32_t n = done_a + 17U > j->budget ? j->budget - done_a : 17U;
        if (n != 0U) { good = step(a, n, DB_STOP_BUDGET); done_a += n; }
        n = done_b + 5U > j->budget ? j->budget - done_b : 5U;
        if (good && n != 0U) { good = step(b, n, DB_STOP_BUDGET); done_b += n; }
        if (good && reset_b && !did_reset && done_b >= j->split / 2U) { good = db_reset(b) == DB_OK; done_b = 0U; did_reset = 1; }
        *field = "slice";
    }
    if (good && (done_a != j->budget || done_b != j->budget)) { good = 0; *field = "slice"; }
    if (good) { good = finish(a, &ca, &fa) && finish(b, &cb, &fb); *field = "drain"; }
    if (good) { const char *d = differs(whole, &fa); if (d == NULL) d = differs(whole, &fb); good = d == NULL; if (!good) *field = d; }
    db_destroy(a); db_destroy(b);
    return good;
}
static int mode_interleave(const job *j) {
    static final_state whole;
    const char *field = "reference";
    if (!reference(j, &whole)) return refuse_mode("interleave", 0U, 0U, field);
    for (uint32_t reset_b = 0U; reset_b < 2U; ++reset_b)
        if (!interleave_case(j, &whole, (int)reset_b, &field)) return refuse_mode("interleave", 0U, reset_b, field);
    puts("INTERLEAVE two-instances identical");
    return 0;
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
int main(int argc, char **argv) {
    const char *profile = NULL, *path = NULL;
    uint32_t size = 0U, load = 0U, entry = 0U, budget = 0U, then = 0U, split = 200U;
    const char *mode = "whole";
    unsigned seen = 0U;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) return failure(profile, "arguments", 3);
        unsigned flag = 0U;
        if (strcmp(argv[i], "--profile") == 0) { flag = 1U; profile = argv[i + 1]; }
        else if (strcmp(argv[i], "--image") == 0) { flag = 2U; path = argv[i + 1]; }
        else if (strcmp(argv[i], "--size") == 0) { flag = 4U; if (!number(argv[i + 1], &size) || size < 1U || size > IMAGE_CAP) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--load") == 0) { flag = 8U; if (!number(argv[i + 1], &load)) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--entry") == 0) { flag = 16U; if (!number(argv[i + 1], &entry)) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--budget") == 0) { flag = 32U; if (!number(argv[i + 1], &budget)) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--mode") == 0) { flag = 128U; mode = argv[i + 1]; }
        else if (strcmp(argv[i], "--split") == 0) { flag = 256U; if (!number(argv[i + 1], &split)) return failure(profile, "arguments", 3); }
        else if (strcmp(argv[i], "--then") == 0) { flag = 64U; if (!number(argv[i + 1], &then)) return failure(profile, "arguments", 3); }
        else return failure(profile, "arguments", 3);
        if ((seen & flag) != 0U) return failure(profile, "arguments", 3);
        seen |= flag;
    }
    if ((seen & 63U) != 63U) {
        fputs("usage: db-outside-run --profile ID --image PATH --size N --load ADDR --entry ADDR --budget N [--then N] [--mode whole|sweep|reset|interleave] [--split N]\n", stderr);
        return failure(profile, "arguments", 3);
    }
    /* Sweep replays every split, so its work is quadratic in the budget. */
    if (strcmp(mode, "sweep") == 0 && budget > SWEEP_MAX_BUDGET)
        return failure(profile, "arguments", 3);
    static uint8_t bytes[IMAGE_CAP];
    FILE *file = fopen(path, "rb");
    if (file == NULL) return failure(profile, "file", 3);
    const size_t length = fread(bytes, 1U, (size_t)size, file);
    uint8_t probe;
    const size_t extra = length == (size_t)size ? fread(&probe, 1U, 1U, file) : 0U;
    const int read_failed = ferror(file); const int at_end = feof(file);
    const int close_failed = fclose(file);
    if (read_failed || close_failed || length != (size_t)size || extra != 0U || !at_end) return failure(profile, "file", 3);
    if (strcmp(mode, "whole") != 0) {
        const job work = {profile, bytes, (size_t)size, load, entry, budget, split};
        if (budget < 2U) return failure(profile, "arguments", 3);
        if (strcmp(mode, "sweep") == 0) return mode_sweep(&work);
        if (split >= budget) return failure(profile, "arguments", 3);
        if (strcmp(mode, "reset") == 0) return mode_reset(&work);
        if (strcmp(mode, "interleave") == 0) return mode_interleave(&work);
        return failure(profile, "arguments", 3);
    }
    db_machine *machine = NULL;
    if (db_create(profile, &machine) != DB_OK) return failure(profile, "create", 3);
    if (db_load(machine, bytes, (size_t)size, load, entry) != DB_OK) { db_destroy(machine); return failure(profile, "load", 3); }
    db_run_result result;
    if (db_run(machine, budget, &result) != DB_OK) { db_destroy(machine); return failure(profile, "run", 3); }
    db_snapshot snapshot;
    if (db_inspect(machine, &snapshot) != DB_OK) { db_destroy(machine); return failure(profile, "inspect", 5); }
    db_run_result second = {DB_STOP_BUDGET, 0U, 0U, 0U, 0U, 0U, 0U};
    if ((seen & 64U) != 0U && db_run(machine, then, &second) != DB_OK) { db_destroy(machine); return failure(profile, "run", 3); }
    static uint8_t serial[SERIAL_BUFFER];
    db_serial_snapshot drained = {0}, held;
    const db_status query_status = db_drain_serial(machine, NULL, 0U, &held);
    const db_status serial_status = query_status == DB_OK ? db_drain_serial(machine, serial, sizeof serial, &drained) : query_status;
    if (serial_status != DB_OK && serial_status != DB_UNSUPPORTED) { db_destroy(machine); return failure(profile, "drain", 5); }
    fputs("{\"profile\":", stdout); json_string(profile);
    printf(",\"status\":\"%s\",\"stop\":%d,\"retired\":%" PRIu32 ",\"cumulative_retired\":%" PRIu64
           ",\"pc\":%" PRIu32 ",\"fault_address\":%" PRIu32 ",\"opcode\":%" PRIu16
           ",\"pending_branch\":%" PRIu32 ",\"t\":%" PRIu32 ",\"gpr\":[",
           result.stop == DB_STOP_BUDGET ? "budget" : "stopped", (int)result.stop, result.retired,
           result.cumulative_retired, result.pc, result.fault_address, result.opcode,
           snapshot.pending_branch, snapshot.t);
    for (unsigned r = 0U; r < 16U; ++r) printf("%s%" PRIu32, r == 0U ? "" : ",", snapshot.gpr[r]);
    fputs("],\"serial_hex\":", stdout);
    if (serial_status == DB_OK) {
        putchar('"');
        for (uint32_t i = 0U; i < drained.copied; ++i) printf("%02x", (unsigned)serial[i]);
        printf("\",\"serial_pending\":%" PRIu32 ",\"serial_start\":%" PRIu64 ",\"serial_end\":%" PRIu64
               ",\"bit_rate\":%" PRIu32, held.pending, drained.start_offset, drained.end_offset,
               drained.bit_rate_register);
    } else fputs("\"unsupported\"", stdout);
    if ((seen & 64U) != 0U) printf(",\"second_stop\":%d,\"second_retired\":%" PRIu32, (int)second.stop, second.retired);
    fputs("}\n", stdout);
    db_destroy(machine);
    return result.stop == DB_STOP_BUDGET ? 0 : 4;
}
