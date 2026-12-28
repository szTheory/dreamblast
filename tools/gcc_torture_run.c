#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dreamblast/dreamblast.h"

#define IMAGE_CAP DB_PROGRAM_IMAGE_MAX
#define TOTAL_BUDGET_CAP UINT32_C(800000000)

static int failure(const char *reason) {
    printf("{\"schema\":1,\"status\":\"refused\",\"reason\":\"%s\"}\n", reason);
    return 3;
}

static int parse_u32(const char *text, uint32_t *out) {
    if (text == NULL || text[0] == '\0' || text[0] == '-') return 0;
    errno = 0;
    char *end = NULL;
    const uintmax_t value = strtoumax(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

static const char *stop_name(db_stop stop) {
    switch (stop) {
    case DB_STOP_BUDGET: return "budget";
    case DB_STOP_UNSUPPORTED_OPCODE: return "unsupported_opcode";
    case DB_STOP_FETCH_FAULT: return "fetch_fault";
    case DB_STOP_STORE_FAULT: return "store_fault";
    case DB_STOP_LOAD_FAULT: return "load_fault";
    case DB_STOP_ILLEGAL_SLOT: return "illegal_slot";
    case DB_STOP_MAPLE_FAULT: return "maple_fault";
    case DB_STOP_AICA_FAULT: return "aica_fault";
    case DB_STOP_PROGRAM_RETURN: return "program_return";
    case DB_STOP_SERIAL_FULL: return "serial_full";
    case DB_STOP_BIOS_VECTOR: return "bios_vector";
    case DB_STOP_BL1_EXCEPTION: return "bl1_exception";
    }
    return "invalid_stop";
}

static void json_string(const char *value) {
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)value; *p != 0U; ++p) {
        if (*p == '"' || *p == '\\') { putchar('\\'); putchar((int)*p); }
        else if (*p < 32U) printf("\\u%04x", (unsigned)*p);
        else putchar((int)*p);
    }
    putchar('"');
}

int main(int argc, char **argv) {
    const char *image_path = NULL;
    uint32_t image_size = 0U, budget = 0U, chunk = 0U;
    unsigned seen = 0U;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) return failure("arguments");
        unsigned flag = 0U;
        if (strcmp(argv[i], "--image") == 0) { flag = 1U; image_path = argv[i + 1]; }
        else if (strcmp(argv[i], "--size") == 0) { flag = 2U; if (!parse_u32(argv[i + 1], &image_size)) return failure("arguments"); }
        else if (strcmp(argv[i], "--budget") == 0) { flag = 4U; if (!parse_u32(argv[i + 1], &budget)) return failure("arguments"); }
        else if (strcmp(argv[i], "--chunk") == 0) { flag = 8U; if (!parse_u32(argv[i + 1], &chunk)) return failure("arguments"); }
        else return failure("arguments");
        if ((seen & flag) != 0U) return failure("arguments");
        seen |= flag;
    }
    if (seen != 15U || image_path == NULL || image_size == 0U || image_size > IMAGE_CAP
        || budget == 0U || budget > TOTAL_BUDGET_CAP || chunk == 0U || chunk > DB_MAX_BUDGET)
        return failure("bounds");

    static uint8_t image[IMAGE_CAP];
    FILE *file = fopen(image_path, "rb");
    if (file == NULL) return failure("image_open");
    const size_t got = fread(image, 1U, (size_t)image_size, file);
    const int read_error = ferror(file);
    const int extra = fgetc(file);
    const int close_error = fclose(file);
    if (read_error || close_error != 0 || got != (size_t)image_size || extra != EOF)
        return failure("image_size");

    db_profile profile;
    if (db_get_profile(DB_PROGRAM_PROFILE_ID, &profile) != DB_OK
        || profile.id == NULL || strcmp(profile.id, DB_PROGRAM_PROFILE_ID) != 0
        || profile.entry != DB_PROGRAM_ENTRY || profile.stack != DB_PROGRAM_STACK
        || profile.image_max != DB_PROGRAM_IMAGE_MAX || profile.max_budget != DB_MAX_BUDGET)
        return failure("profile");
    db_machine *machine = NULL;
    if (db_create(DB_PROGRAM_PROFILE_ID, &machine) != DB_OK || machine == NULL)
        return failure("create");
    if (db_load(machine, image, (size_t)image_size, DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) != DB_OK) {
        db_destroy(machine);
        return failure("load");
    }

    db_run_result last = {DB_STOP_BUDGET, 0U, 0U, 0U, DB_PROGRAM_ENTRY, 0U, 0U};
    uint32_t retired = 0U, run_calls = 0U;
    while (retired < budget) {
        const uint32_t remaining = budget - retired;
        const uint32_t requested = remaining < chunk ? remaining : chunk;
        if (db_run(machine, requested, &last) != DB_OK || last.requested != requested
            || last.retired > requested || retired > budget - last.retired
            || last.cumulative_retired != (uint64_t)retired + last.retired) {
            db_destroy(machine);
            return failure("run");
        }
        retired += last.retired;
        ++run_calls;
        if (last.stop != DB_STOP_BUDGET) break;
        if (last.retired != requested) {
            db_destroy(machine);
            return failure("run_count");
        }
    }

    db_snapshot snapshot;
    if (db_inspect(machine, &snapshot) != DB_OK) {
        db_destroy(machine);
        return failure("inspect");
    }
    /* A zero-retire sentinel probe classifies a return reached on the exact
       guest-work limit without allowing one more instruction to retire. */
    if (retired == budget && last.stop == DB_STOP_BUDGET
        && snapshot.pc == DB_PROGRAM_EXIT && snapshot.pending_branch == 0U) {
        db_run_result probe;
        if (db_run(machine, 1U, &probe) != DB_OK || probe.requested != 1U
            || probe.cumulative_retired != retired || probe.retired != 0U
            || probe.stop != DB_STOP_PROGRAM_RETURN) {
            db_destroy(machine);
            return failure("sentinel_probe");
        }
        last = probe;
        ++run_calls;
        if (db_inspect(machine, &snapshot) != DB_OK) {
            db_destroy(machine);
            return failure("inspect");
        }
    }

    if (snapshot.pc != last.pc || snapshot.retired != retired) {
        db_destroy(machine);
        return failure("state_mismatch");
    }

    uint32_t fault_opcode_value = 0U;
    uint32_t fault_opcode_address = 0U;
    int have_fault_opcode = 0;
    if (last.stop != DB_STOP_BUDGET && last.stop != DB_STOP_PROGRAM_RETURN
        && snapshot.pc >= DB_PROGRAM_ENTRY && snapshot.pc <= DB_PROGRAM_ENTRY + image_size - 2U
        && (snapshot.pc & 1U) == 0U) {
        uint8_t opcode_bytes[2];
        if (db_read_memory(machine, snapshot.pc, opcode_bytes, sizeof opcode_bytes) == DB_OK) {
            fault_opcode_value = (uint32_t)opcode_bytes[0] | ((uint32_t)opcode_bytes[1] << 8U);
            fault_opcode_address = snapshot.pc;
            have_fault_opcode = 1;
        }
    }

    fputs("{\"schema\":1,\"status\":\"observed\",\"profile\":", stdout);
    json_string(profile.id);
    fputs(",\"identity\":", stdout);
    const char *identity = db_build_identity();
    json_string(identity != NULL ? identity : "");
    printf(",\"image_bytes\":%" PRIu32 ",\"load\":%" PRIu32 ",\"entry\":%" PRIu32
           ",\"budget\":%" PRIu32 ",\"chunk\":%" PRIu32 ",\"run_calls\":%" PRIu32
           ",\"retired\":%" PRIu32 ",\"stop\":", image_size, DB_PROGRAM_ENTRY,
           DB_PROGRAM_ENTRY, budget, chunk, run_calls, retired);
    json_string(stop_name(last.stop));
    printf(",\"pc\":%" PRIu32 ",\"fault_address\":%" PRIu32 ",\"fault_opcode_address\":",
           last.pc, last.fault_address);
    if (have_fault_opcode) printf("%" PRIu32, fault_opcode_address); else fputs("null", stdout);
    fputs(",\"fault_opcode\":", stdout);
    if (have_fault_opcode) printf("%" PRIu32, fault_opcode_value); else fputs("null", stdout);
    fputs(",\"gpr\":[", stdout);
    for (unsigned i = 0U; i < 16U; ++i) printf("%s%" PRIu32, i == 0U ? "" : ",", snapshot.gpr[i]);
    printf("],\"t\":%" PRIu32 ",\"pending_branch\":%" PRIu32
           ",\"branch_target\":%" PRIu32 "}\n", snapshot.t, snapshot.pending_branch,
           snapshot.branch_target);
    db_destroy(machine);
    return 0;
}
