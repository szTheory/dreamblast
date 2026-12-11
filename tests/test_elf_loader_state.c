/* End-to-end loader suite. Table-driven rows pin every refusal reason and every
 * accepted shape; the sweeps prove no truncation prefix or fixed byte mutation
 * crashes or over-reads; the load group proves db_load re-validates, db_reset
 * replays, and the flattened path matches the flat path. Observed only through
 * the public loader and Core APIs; expected values are literals from the
 * test-only fixture header. */
#include "dreamblast_elf.h"
#include "dreamblast/dreamblast.h"
#include "db_internal.h"
#include "elf_loader_cases.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

static const char *current_group = "none";
static unsigned checks;

/* Every passing check is counted; a row failure names its group and case so the
 * mutation harness can attribute a kill. */
#define CASE_CHECK(case_id, condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL group=%s case=%s %s:%d: %s\n", \
                      current_group, (case_id), __FILE__, __LINE__, #condition); \
        return 1; \
    } \
    ++checks; \
} while (0)

static const dbelf_limits suite_limits = {
    UINT32_C(0x8c000000), UINT32_C(0x01000000), UINT32_C(0x00020000)
};

/* The canary byte proves a refused call changes nothing in the caller buffer. */
#define ELF_CASE_CANARY UINT8_C(0xA5)

static int buffer_is_canary(const uint8_t *buffer, size_t length) {
    for (size_t i = 0U; i < length; ++i)
        if (buffer[i] != ELF_CASE_CANARY) return 0;
    return 1;
}

static uint32_t read_word(db_machine *machine, uint32_t address) {
    uint8_t observed[4] = {0U, 0U, 0U, 0U};
    if (db_read_memory(machine, address, observed, sizeof(observed)) != DB_OK) return 0U;
    return (uint32_t)observed[0] | ((uint32_t)observed[1] << 8) |
        ((uint32_t)observed[2] << 16) | ((uint32_t)observed[3] << 24);
}

static int snapshot_equal(const db_snapshot *a, const db_snapshot *b) {
    if (a->pc != b->pc || a->loaded != b->loaded || a->retired != b->retired ||
        a->pending_branch != b->pending_branch ||
        a->branch_target != b->branch_target || a->t != b->t) return 0;
    for (unsigned i = 0U; i < 16U; ++i)
        if (a->gpr[i] != b->gpr[i]) return 0;
    return 1;
}

static int group_flat(void) {
    uint8_t elf[ELF_CASE_FILE_BYTES];
    const size_t elf_length = elf_case_build_valid(elf, sizeof(elf));
    CASE_CHECK("build", elf_length == (size_t)ELF_CASE_FILE_BYTES);

    uint8_t out[ELF_CASE_SCRATCH_BYTES];
    memset(out, ELF_CASE_CANARY, sizeof(out));
    dbelf_image info;
    memset(&info, 0, sizeof(info));
    const dbelf_status status =
        dbelf_flatten(elf, elf_length, &suite_limits, out, sizeof(out), &info);

    CASE_CHECK("status", status == DBELF_OK);
    CASE_CHECK("reason", info.reason == DBELF_NONE);
    CASE_CHECK("offset", info.reason_file_offset == 0U);
    CASE_CHECK("load", info.load_address == ELF_CASE_LOAD_ADDRESS);
    CASE_CHECK("entry", info.entry == ELF_CASE_ENTRY);
    CASE_CHECK("segments", info.segments == ELF_CASE_SEGMENTS);
    CASE_CHECK("length", info.length == (size_t)ELF_CASE_IMAGE_LENGTH);
    CASE_CHECK("flags", info.flags == ELF_CASE_FLAGS);
    CASE_CHECK("code-low", out[0] == UINT8_C(0x03) && out[1] == UINT8_C(0xd1));
    CASE_CHECK("completion-low",
               out[0x14] == UINT8_C(0x0d) && out[0x15] == UINT8_C(0x60));

    CASE_CHECK("name-none", strcmp(dbelf_reason_name(DBELF_NONE), "none") == 0);
    CASE_CHECK("name-magic",
               strcmp(dbelf_reason_name(DBELF_BAD_MAGIC), "bad_magic") == 0);
    CASE_CHECK("name-last",
               strcmp(dbelf_reason_name(DBELF_VADDR_PADDR_MISMATCH),
                      "vaddr_paddr_mismatch") == 0);

    /* A refused call leaves the caller image and success metadata untouched. */
    uint8_t bad[ELF_CASE_FILE_BYTES];
    memcpy(bad, elf, sizeof(bad));
    bad[0] = UINT8_C(0x00);
    uint8_t guarded[ELF_CASE_SCRATCH_BYTES];
    memset(guarded, ELF_CASE_CANARY, sizeof(guarded));
    dbelf_image refusal;
    refusal.load_address = UINT32_C(0xdeadbeef);
    refusal.entry = UINT32_C(0xdeadbeee);
    refusal.segments = UINT32_C(99);
    refusal.length = (size_t)12345;
    refusal.flags = UINT32_C(0x7777);
    const dbelf_status refused =
        dbelf_flatten(bad, sizeof(bad), &suite_limits, guarded, sizeof(guarded), &refusal);
    CASE_CHECK("refused-status", refused == DBELF_REFUSED);
    CASE_CHECK("refused-reason", refusal.reason == DBELF_BAD_MAGIC);
    CASE_CHECK("refused-offset", refusal.reason_file_offset == 0U);
    CASE_CHECK("refused-load", refusal.load_address == UINT32_C(0xdeadbeef));
    CASE_CHECK("refused-entry", refusal.entry == UINT32_C(0xdeadbeee));
    CASE_CHECK("refused-segments", refusal.segments == UINT32_C(99));
    CASE_CHECK("refused-length", refusal.length == (size_t)12345);
    CASE_CHECK("refused-flags", refusal.flags == UINT32_C(0x7777));
    CASE_CHECK("refused-canary", buffer_is_canary(guarded, sizeof(guarded)));
    return 0;
}

static int group_refusals(void) {
    static uint8_t file[ELF_CASE_MAX_FILE_BYTES];
    for (size_t i = 0U; i < ELF_CASE_REFUSAL_COUNT; ++i) {
        const elf_refusal_case *row = &elf_case_refusal_rows[i];
        const size_t length = elf_case_build_refusal(row, file, sizeof(file));
        CASE_CHECK(row->id, length != 0U);

        uint8_t out[ELF_CASE_SCRATCH_BYTES];
        memset(out, ELF_CASE_CANARY, sizeof(out));
        dbelf_image info;
        memset(&info, 0, sizeof(info));
        const dbelf_status status =
            dbelf_flatten(file, length, &suite_limits, out, sizeof(out), &info);

        CASE_CHECK(row->id, status == DBELF_REFUSED);
        CASE_CHECK(row->id, info.reason == row->reason);
        CASE_CHECK(row->id, info.reason_file_offset == row->file_offset);
        CASE_CHECK(row->id,
                   strcmp(dbelf_reason_name(info.reason), row->name) == 0);
        CASE_CHECK(row->id, buffer_is_canary(out, sizeof(out)));

        /* The odd-address row also pins the entry-field odd check. This entry
         * lies inside the executable segment's file bytes, so only the
         * dedicated even-entry refusal can catch it; a regression that dropped
         * that check would return DBELF_OK here. */
        if (strcmp(row->id, "odd-address") == 0) {
            const size_t entry_length = elf_case_build_valid(file, sizeof(file));
            CASE_CHECK("odd-entry", entry_length == (size_t)ELF_CASE_FILE_BYTES);
            CASE_CHECK("odd-entry",
                       elf_case_apply_patches(file, entry_length,
                                              elf_case_patch_odd_entry, 1U));
            memset(out, ELF_CASE_CANARY, sizeof(out));
            dbelf_image entry_info;
            memset(&entry_info, 0, sizeof(entry_info));
            const dbelf_status entry_status =
                dbelf_flatten(file, entry_length, &suite_limits, out, sizeof(out),
                              &entry_info);
            CASE_CHECK("odd-entry", entry_status == DBELF_REFUSED);
            CASE_CHECK("odd-entry",
                       entry_info.reason == DBELF_ODD_ADDRESS_OR_LENGTH);
            CASE_CHECK("odd-entry", entry_info.reason_file_offset == 24U);
            CASE_CHECK("odd-entry",
                       strcmp(dbelf_reason_name(entry_info.reason),
                              "odd_address_or_length") == 0);
            CASE_CHECK("odd-entry", buffer_is_canary(out, sizeof(out)));
        }
    }

    /* Degenerate inputs are not rows and must refuse before any read. */
    uint8_t out[ELF_CASE_SCRATCH_BYTES];
    memset(out, ELF_CASE_CANARY, sizeof(out));
    dbelf_image info;
    memset(&info, 0, sizeof(info));
    CASE_CHECK("null-elf",
               dbelf_flatten(NULL, 16U, &suite_limits, out, sizeof(out), &info) ==
                   DBELF_INVALID_ARGUMENT);
    CASE_CHECK("zero-length",
               dbelf_flatten(file, 0U, &suite_limits, out, sizeof(out), &info) ==
                   DBELF_INVALID_ARGUMENT);
#if SIZE_MAX > UINT32_MAX
    /* A declared file longer than the 32-bit reason field can address is
     * refused before any offset arithmetic; the small buffer is never read. */
    dbelf_limits huge_limits;
    huge_limits.ram_base = UINT32_C(0x8c000000);
    huge_limits.ram_size = UINT32_C(0x01000000);
    huge_limits.image_max = UINT32_MAX;
    const size_t huge_length = (size_t)UINT32_MAX + 1U;
    dbelf_image huge_info;
    memset(&huge_info, 0, sizeof(huge_info));
    CASE_CHECK("length-cap",
               dbelf_flatten(file, huge_length, &huge_limits, out, sizeof(out),
                             &huge_info) == DBELF_REFUSED);
    CASE_CHECK("length-cap-reason", huge_info.reason == DBELF_TOO_LARGE);
    CASE_CHECK("length-cap-offset", huge_info.reason_file_offset == UINT32_MAX);
#endif
    CASE_CHECK("degenerate-canary", buffer_is_canary(out, sizeof(out)));
    return 0;
}

static int group_positives(void) {
    static uint8_t file[ELF_CASE_MAX_FILE_BYTES];
    static uint8_t out[ELF_CASE_MAX_SPAN];
    for (size_t i = 0U; i < ELF_CASE_POSITIVE_COUNT; ++i) {
        const elf_positive_case *row = &elf_case_positive_rows[i];
        const size_t length = row->build(file, sizeof(file));
        CASE_CHECK(row->id, length != 0U);

        memset(out, UINT8_C(0x5a), sizeof(out));
        dbelf_image info;
        memset(&info, 0xff, sizeof(info));
        const size_t capacity = row->capacity != 0U ? row->capacity : sizeof(out);
        const dbelf_status status =
            dbelf_flatten(file, length, &suite_limits, out, capacity, &info);

        CASE_CHECK(row->id, status == DBELF_OK);
        CASE_CHECK(row->id, info.load_address == row->load_address);
        CASE_CHECK(row->id, info.entry == row->entry);
        CASE_CHECK(row->id, info.segments == row->segments);
        CASE_CHECK(row->id, info.flags == row->flags);
        CASE_CHECK(row->id, info.length == row->length);
        CASE_CHECK(row->id, info.reason == DBELF_NONE);
        CASE_CHECK(row->id, info.reason_file_offset == 0U);

        if (strcmp(row->id, "odd-filesz") == 0) {
            /* p_filesz == p_memsz == 23 makes the span odd: the flattened
             * length rounds up to 24 and the last byte is zero-filled. */
            CASE_CHECK(row->id, info.length == (size_t)ELF_CASE_IMAGE_LENGTH);
            CASE_CHECK(row->id, out[0x14] == UINT8_C(0x0d));
            CASE_CHECK(row->id, out[0x15] == UINT8_C(0x60));
            CASE_CHECK(row->id, out[0x16] == UINT8_C(0x0d));
            CASE_CHECK(row->id, out[0x17] == UINT8_C(0x00));
        }
        if (strcmp(row->id, "bss-tail") == 0) {
            unsigned zero_tail = 1U;
            for (size_t b = 24U; b < 48U; ++b)
                if (out[b] != UINT8_C(0x00)) zero_tail = 0U;
            CASE_CHECK(row->id, zero_tail == 1U);
        }
    }

    /* A too-small output capacity is DBELF_CAPACITY with the span reason and an
     * untouched short buffer. */
    const size_t length = elf_case_build_valid(file, sizeof(file));
    CASE_CHECK("capacity-build", length == (size_t)ELF_CASE_FILE_BYTES);
    uint8_t small[ELF_CASE_SCRATCH_BYTES];
    memset(small, ELF_CASE_CANARY, sizeof(small));
    dbelf_image info;
    memset(&info, 0, sizeof(info));
    const dbelf_status capacity_status =
        dbelf_flatten(file, length, &suite_limits, small, 23U, &info);
    CASE_CHECK("capacity-status", capacity_status == DBELF_CAPACITY);
    CASE_CHECK("capacity-reason", info.reason == DBELF_SPAN_TOO_LARGE);
    CASE_CHECK("capacity-offset", info.reason_file_offset == 0U);
    CASE_CHECK("capacity-canary", buffer_is_canary(small, sizeof(small)));

    /* The same bytes flatten twice to identical output and metadata. */
    static uint8_t out_a[ELF_CASE_MAX_SPAN];
    static uint8_t out_b[ELF_CASE_MAX_SPAN];
    dbelf_image info_a;
    dbelf_image info_b;
    memset(&info_a, 0, sizeof(info_a));
    memset(&info_b, 0, sizeof(info_b));
    const dbelf_status status_a =
        dbelf_flatten(file, length, &suite_limits, out_a, sizeof(out_a), &info_a);
    const dbelf_status status_b =
        dbelf_flatten(file, length, &suite_limits, out_b, sizeof(out_b), &info_b);
    CASE_CHECK("determinism-status", status_a == DBELF_OK && status_b == DBELF_OK);
    CASE_CHECK("determinism-length", info_a.length == info_b.length);
    CASE_CHECK("determinism-bytes",
               memcmp(out_a, out_b, info_a.length) == 0);

    /* The payload is read through explicit little-endian rules, so the flattened
     * bytes are host-independent. */
    CASE_CHECK("endian-code", out_a[0] == UINT8_C(0x03) && out_a[1] == UINT8_C(0xd1));
    CASE_CHECK("endian-completion",
               out_a[0x14] == UINT8_C(0x0d) && out_a[0x15] == UINT8_C(0x60) &&
               out_a[0x16] == UINT8_C(0x0d) && out_a[0x17] == UINT8_C(0x60));

    /* An odd image_max cannot admit an odd span: the rounded length would be
     * image_max + 1, so the call is refused instead of exceeding the cap. */
    static const elf_patch odd_cap_patches[] = {
        {68U, 4U, UINT32_C(23)}, {72U, 4U, UINT32_C(23)}
    };
    const size_t odd_cap_length =
        elf_case_build_single(file, sizeof(file), odd_cap_patches, 2U, 0U);
    CASE_CHECK("odd-cap-build", odd_cap_length == (size_t)ELF_CASE_FILE_BYTES);
    dbelf_limits odd_cap_limits = suite_limits;
    odd_cap_limits.image_max = UINT32_C(23);
    uint8_t odd_cap_out[ELF_CASE_SCRATCH_BYTES];
    memset(odd_cap_out, ELF_CASE_CANARY, sizeof(odd_cap_out));
    dbelf_image odd_cap_info;
    memset(&odd_cap_info, 0, sizeof(odd_cap_info));
    const dbelf_status odd_cap_status =
        dbelf_flatten(file, odd_cap_length, &odd_cap_limits, odd_cap_out,
                      sizeof(odd_cap_out), &odd_cap_info);
    CASE_CHECK("odd-cap-status", odd_cap_status == DBELF_REFUSED);
    CASE_CHECK("odd-cap-reason", odd_cap_info.reason == DBELF_SPAN_TOO_LARGE);
    CASE_CHECK("odd-cap-offset", odd_cap_info.reason_file_offset == 0U);
    CASE_CHECK("odd-cap-canary", buffer_is_canary(odd_cap_out, sizeof(odd_cap_out)));
    return 0;
}

static uint64_t sweep_mix(uint64_t hash, const dbelf_image *info,
                          dbelf_status status) {
    hash = hash * UINT64_C(1099511628211) ^ (uint64_t)(unsigned)status;
    hash = hash * UINT64_C(1099511628211) ^ (uint64_t)(unsigned)info->reason;
    hash = hash * UINT64_C(1099511628211) ^ (uint64_t)info->length;
    return hash;
}

static int sweep_pass(uint64_t *hash_out) {
    static uint8_t file[ELF_CASE_MAX_FILE_BYTES];
    static uint8_t out[ELF_CASE_MAX_SPAN];
    uint64_t hash = UINT64_C(1469598103934665603);

    const size_t fixture = elf_case_build_sweep_file(file, sizeof(file));
    CASE_CHECK("fixture", fixture == (size_t)ELF_CASE_SWEEP_FILE_BYTES);

    /* Every prefix that cuts the header, the program-header table or a PT_LOAD's
     * file bytes refuses instead of crashing or over-reading. */
    for (size_t length = 1U; length <= ELF_CASE_TRUNCATION_REFUSAL_END; ++length) {
        dbelf_image info;
        memset(&info, 0, sizeof(info));
        const dbelf_status status =
            dbelf_flatten(file, length, &suite_limits, out, sizeof(out), &info);
        CASE_CHECK("truncation-refusal", status == DBELF_REFUSED);
        hash = sweep_mix(hash, &info, status);
    }
    /* Prefixes that cut only the ignored trailing region still load. */
    for (size_t length = ELF_CASE_TRUNCATION_VALID_START;
         length <= ELF_CASE_TRUNCATION_VALID_END; ++length) {
        dbelf_image info;
        memset(&info, 0, sizeof(info));
        const dbelf_status status =
            dbelf_flatten(file, length, &suite_limits, out, sizeof(out), &info);
        CASE_CHECK("truncation-valid", status == DBELF_OK);
        hash = sweep_mix(hash, &info, status);
    }

    /* Each header byte at three fixed values: refuse or still load, never crash
     * or over-read. */
    for (uint32_t byte = 0U; byte < ELF_CASE_EHDR_BYTES; ++byte) {
        for (uint32_t v = 0U; v < ELF_CASE_HEADER_VALUES; ++v) {
            memset(file, 0, sizeof(file));
            const size_t length = elf_case_build_valid(file, sizeof(file));
            CASE_CHECK("header-build", length == (size_t)ELF_CASE_FILE_BYTES);
            file[byte] = elf_case_sweep_values[v];
            dbelf_image info;
            memset(&info, 0, sizeof(info));
            const dbelf_status status =
                dbelf_flatten(file, length, &suite_limits, out, sizeof(out), &info);
            CASE_CHECK("header-sweep",
                       status == DBELF_OK || status == DBELF_REFUSED);
            hash = sweep_mix(hash, &info, status);
        }
    }

    /* Each program-header byte at three fixed values. */
    for (uint32_t byte = 0U; byte < ELF_CASE_PHDR_BYTES; ++byte) {
        for (uint32_t v = 0U; v < ELF_CASE_HEADER_VALUES; ++v) {
            memset(file, 0, sizeof(file));
            const size_t length = elf_case_build_valid(file, sizeof(file));
            CASE_CHECK("phdr-build", length == (size_t)ELF_CASE_FILE_BYTES);
            file[ELF_CASE_EHDR_BYTES + byte] = elf_case_sweep_values[v];
            dbelf_image info;
            memset(&info, 0, sizeof(info));
            const dbelf_status status =
                dbelf_flatten(file, length, &suite_limits, out, sizeof(out), &info);
            CASE_CHECK("phdr-sweep",
                       status == DBELF_OK || status == DBELF_REFUSED);
            hash = sweep_mix(hash, &info, status);
        }
    }

    *hash_out = hash;
    return 0;
}

static int group_sweep(void) {
    uint64_t first = 0U;
    uint64_t second = 0U;
    if (sweep_pass(&first) != 0) return 1;
    if (sweep_pass(&second) != 0) return 1;
    CASE_CHECK("determinism", first == second);
    return 0;
}

static int group_load(void) {
    static uint8_t elf[ELF_CASE_MAX_FILE_BYTES];
    uint8_t flat[ELF_CASE_SCRATCH_BYTES];
    dbelf_image info;
    memset(&info, 0, sizeof(info));
    const size_t elf_length = elf_case_build_valid(elf, sizeof(elf));
    CASE_CHECK("build", elf_length == (size_t)ELF_CASE_FILE_BYTES);
    CASE_CHECK("flatten",
               dbelf_flatten(elf, elf_length, &suite_limits, flat, sizeof(flat),
                             &info) == DBELF_OK);

    db_machine *machine = NULL;
    CASE_CHECK("create", db_create(DB_PROGRAM_PROFILE_ID, &machine) == DB_OK);
    CASE_CHECK("load", db_load(machine, flat, info.length, info.load_address,
                               info.entry) == DB_OK);

    db_run_result result;
    memset(&result, 0, sizeof(result));
    CASE_CHECK("run", db_run(machine, UINT32_C(16), &result) == DB_OK);
    CASE_CHECK("stop", result.stop == DB_STOP_PROGRAM_RETURN);
    CASE_CHECK("completion",
               read_word(machine, ELF_CASE_STORE_ADDRESS) == ELF_CASE_COMPLETION);

    /* A tampered flat span is refused by db_load and the machine state is kept. */
    db_snapshot before;
    db_snapshot after;
    memset(&before, 0, sizeof(before));
    memset(&after, 0, sizeof(after));
    CASE_CHECK("inspect-before", db_inspect(machine, &before) == DB_OK);
    CASE_CHECK("tampered-load",
               db_load(machine, flat, info.length, info.load_address,
                       info.load_address + (uint32_t)info.length) ==
                   DB_INVALID_ARGUMENT);
    CASE_CHECK("inspect-after", db_inspect(machine, &after) == DB_OK);
    CASE_CHECK("state-preserved", snapshot_equal(&before, &after));

    /* db_reset replays the retained image and clears the diagnostic state. */
    CASE_CHECK("reset", db_reset(machine) == DB_OK);
    db_snapshot reset_state;
    memset(&reset_state, 0, sizeof(reset_state));
    CASE_CHECK("inspect-reset", db_inspect(machine, &reset_state) == DB_OK);
    CASE_CHECK("reset-pc", reset_state.pc == info.entry);
    CASE_CHECK("reset-retired", reset_state.retired == 0U);
    memset(&result, 0, sizeof(result));
    CASE_CHECK("rerun", db_run(machine, UINT32_C(16), &result) == DB_OK);
    CASE_CHECK("rerun-stop", result.stop == DB_STOP_PROGRAM_RETURN);
    CASE_CHECK("rerun-completion",
               read_word(machine, ELF_CASE_STORE_ADDRESS) == ELF_CASE_COMPLETION);

    /* A second distinct image replaces the first; reset replays the second. */
    static uint8_t elf2[ELF_CASE_MAX_FILE_BYTES];
    uint8_t flat2[ELF_CASE_SCRATCH_BYTES];
    dbelf_image info2;
    memset(&info2, 0, sizeof(info2));
    const size_t elf2_length = elf_case_p_second_image(elf2, sizeof(elf2));
    CASE_CHECK("build2", elf2_length == (size_t)ELF_CASE_FILE_BYTES);
    CASE_CHECK("flatten2",
               dbelf_flatten(elf2, elf2_length, &suite_limits, flat2,
                             sizeof(flat2), &info2) == DBELF_OK);
    CASE_CHECK("load2", db_load(machine, flat2, info2.length, info2.load_address,
                                info2.entry) == DB_OK);
    db_snapshot second_state;
    memset(&second_state, 0, sizeof(second_state));
    CASE_CHECK("inspect-second", db_inspect(machine, &second_state) == DB_OK);
    CASE_CHECK("second-pc", second_state.pc == info2.entry);
    CASE_CHECK("second-loaded", second_state.loaded == 1U);
    CASE_CHECK("reset2", db_reset(machine) == DB_OK);
    db_snapshot second_reset;
    memset(&second_reset, 0, sizeof(second_reset));
    CASE_CHECK("inspect-reset2", db_inspect(machine, &second_reset) == DB_OK);
    CASE_CHECK("reset2-pc", second_reset.pc == info2.entry);
    uint8_t second_word[4] = {0U, 0U, 0U, 0U};
    CASE_CHECK("reset2-read",
               db_read_memory(machine, info2.load_address, second_word,
                              sizeof(second_word)) == DB_OK);
    CASE_CHECK("reset2-bytes", memcmp(second_word, flat2, 4U) == 0);

    /* The flat path and the ELF path yield the same machine state and RAM for
     * the same guest. */
    uint8_t flat3[ELF_CASE_SCRATCH_BYTES];
    dbelf_image info3;
    memset(&info3, 0, sizeof(info3));
    CASE_CHECK("reflatten",
               dbelf_flatten(elf, elf_length, &suite_limits, flat3,
                             sizeof(flat3), &info3) == DBELF_OK);
    db_machine *flat_machine = NULL;
    db_machine *elf_machine = NULL;
    CASE_CHECK("create-flat", db_create(DB_PROGRAM_PROFILE_ID, &flat_machine) == DB_OK);
    CASE_CHECK("create-elf", db_create(DB_PROGRAM_PROFILE_ID, &elf_machine) == DB_OK);
    CASE_CHECK("load-flat",
               db_load(flat_machine, flat, info.length, info.load_address,
                       info.entry) == DB_OK);
    CASE_CHECK("load-elf",
               db_load(elf_machine, flat3, info3.length, info3.load_address,
                       info3.entry) == DB_OK);
    db_snapshot flat_state;
    db_snapshot elf_state;
    memset(&flat_state, 0, sizeof(flat_state));
    memset(&elf_state, 0, sizeof(elf_state));
    CASE_CHECK("inspect-flat", db_inspect(flat_machine, &flat_state) == DB_OK);
    CASE_CHECK("inspect-elf", db_inspect(elf_machine, &elf_state) == DB_OK);
    CASE_CHECK("hash-equality", snapshot_equal(&flat_state, &elf_state));
    uint8_t flat_ram[ELF_CASE_SCRATCH_BYTES];
    uint8_t elf_ram[ELF_CASE_SCRATCH_BYTES];
    CASE_CHECK("read-flat",
               db_read_memory(flat_machine, info.load_address, flat_ram,
                              info.length) == DB_OK);
    CASE_CHECK("read-elf",
               db_read_memory(elf_machine, info3.load_address, elf_ram,
                              info3.length) == DB_OK);
    CASE_CHECK("ram-equality", memcmp(flat_ram, elf_ram, info.length) == 0);

    db_destroy(flat_machine);
    db_destroy(elf_machine);
    db_destroy(machine);
    return 0;
}

/* The declared ELF boot profile: one synthesized image boots to the profile's
 * declared state and returns through the existing program-return path. Private
 * db_internal.h reads assert SR/VBR/FPSCR/PR/T/PC/SP/GPR directly. The same
 * group then covers the 128 KiB non-empty-.bss window, the reserved region,
 * double-load determinism and the six zero syscall slots. */
static int group_elf_profile(void) {
    uint8_t elf[ELF_CASE_FILE_BYTES];
    const size_t elf_length = elf_case_build_valid(elf, sizeof(elf));
    CASE_CHECK("ep-build", elf_length == (size_t)ELF_CASE_FILE_BYTES);

    static uint8_t flat[ELF_CASE_MAX_SPAN];
    dbelf_image info;
    memset(&info, 0, sizeof(info));
    CASE_CHECK("ep-flatten",
               dbelf_flatten(elf, elf_length, &suite_limits, flat, sizeof(flat),
                             &info) == DBELF_OK);
    CASE_CHECK("ep-length", info.length == (size_t)ELF_CASE_IMAGE_LENGTH);

    db_machine *machine = NULL;
    CASE_CHECK("ep-create", db_create(DB_ELF_PROFILE_ID, &machine) == DB_OK);
    CASE_CHECK("ep-load", db_load(machine, flat, info.length, info.load_address,
                                  info.entry) == DB_OK);

    CASE_CHECK("ep-sr", machine->sr == UINT32_C(0x400000f0));
    CASE_CHECK("ep-vbr", machine->vbr == 0U);
    CASE_CHECK("ep-fpscr", machine->fpscr == UINT32_C(0x00040000));
    CASE_CHECK("ep-pr", machine->pr == DB_PROGRAM_EXIT);
    CASE_CHECK("ep-t", machine->state.t == 0U);
    CASE_CHECK("ep-pc", machine->state.pc == info.entry);
    CASE_CHECK("ep-sp", machine->state.gpr[15] == UINT32_C(0x8cfffffc));
    unsigned gprs_zero = 1U;
    for (unsigned i = 0U; i < 15U; ++i)
        if (machine->state.gpr[i] != 0U) gprs_zero = 0U;
    CASE_CHECK("ep-gpr-zero", gprs_zero == 1U);

    db_run_result result;
    memset(&result, 0, sizeof(result));
    CASE_CHECK("ep-run", db_run(machine, UINT32_C(16), &result) == DB_OK);
    CASE_CHECK("ep-stop", result.stop == DB_STOP_PROGRAM_RETURN);
    CASE_CHECK("ep-completion",
               read_word(machine, ELF_CASE_STORE_ADDRESS) == ELF_CASE_COMPLETION);

    /* The six syscall slots are plain RAM inside the loader-owned region; load
     * zeroes RAM and the loader refuses segments there, so each reads zero. */
    CASE_CHECK("sl-sysinfo", read_word(machine, UINT32_C(0x8c0000b0)) == 0U);
    CASE_CHECK("sl-romfont", read_word(machine, UINT32_C(0x8c0000b4)) == 0U);
    CASE_CHECK("sl-flashrom", read_word(machine, UINT32_C(0x8c0000b8)) == 0U);
    CASE_CHECK("sl-gd-misc", read_word(machine, UINT32_C(0x8c0000bc)) == 0U);
    CASE_CHECK("sl-gd2", read_word(machine, UINT32_C(0x8c0000c0)) == 0U);
    CASE_CHECK("sl-menu", read_word(machine, UINT32_C(0x8c0000e0)) == 0U);

    /* db_reset relays the declared boot state; the slots stay zero after reset. */
    CASE_CHECK("ep-reset", db_reset(machine) == DB_OK);
    db_snapshot reset_state;
    memset(&reset_state, 0, sizeof(reset_state));
    CASE_CHECK("ep-reset-inspect", db_inspect(machine, &reset_state) == DB_OK);
    CASE_CHECK("ep-reset-pc", reset_state.pc == info.entry);
    CASE_CHECK("ep-reset-retired", reset_state.retired == 0U);
    CASE_CHECK("ep-reset-sr", machine->sr == UINT32_C(0x400000f0));
    CASE_CHECK("ep-reset-fpscr", machine->fpscr == UINT32_C(0x00040000));
    const unsigned slots_zero_after_reset =
        read_word(machine, UINT32_C(0x8c0000b0)) == 0U &&
        read_word(machine, UINT32_C(0x8c0000b4)) == 0U &&
        read_word(machine, UINT32_C(0x8c0000b8)) == 0U &&
        read_word(machine, UINT32_C(0x8c0000bc)) == 0U &&
        read_word(machine, UINT32_C(0x8c0000c0)) == 0U &&
        read_word(machine, UINT32_C(0x8c0000e0)) == 0U;
    CASE_CHECK("sl-zero-after-reset", slots_zero_after_reset == 1U);
    memset(&result, 0, sizeof(result));
    CASE_CHECK("ep-rerun", db_run(machine, UINT32_C(16), &result) == DB_OK);
    CASE_CHECK("ep-rerun-stop", result.stop == DB_STOP_PROGRAM_RETURN);
    db_destroy(machine);

    /* Reserved region: a direct db_load below ram_base + 0x4000 is refused for the
     * ELF profile only; the program profile keeps its prior behaviour. */
    db_machine *reserved_elf = NULL;
    db_machine *reserved_program = NULL;
    CASE_CHECK("rs-create-elf", db_create(DB_ELF_PROFILE_ID, &reserved_elf) == DB_OK);
    CASE_CHECK("rs-create-program",
               db_create(DB_PROGRAM_PROFILE_ID, &reserved_program) == DB_OK);
    CASE_CHECK("rs-elf",
               db_load(reserved_elf, flat, info.length, UINT32_C(0x8c000000),
                       UINT32_C(0x8c000000)) == DB_INVALID_ARGUMENT);
    CASE_CHECK("rs-program",
               db_load(reserved_program, flat, info.length, UINT32_C(0x8c000000),
                       UINT32_C(0x8c000000)) == DB_OK);
    db_destroy(reserved_elf);
    db_destroy(reserved_program);

    /* Standard-layout non-empty .bss: a 0x10080-byte span loads under the ELF
     * profile's 128 KiB capacity and is refused under the program profile's
     * 65,536-byte capacity. */
    static uint8_t bss_elf[ELF_CASE_MAX_FILE_BYTES];
    static uint8_t bss_out[ELF_CASE_MAX_SPAN];
    const size_t bss_file = elf_case_p_std_bss(bss_elf, sizeof(bss_elf));
    CASE_CHECK("bss-build", bss_file != 0U);
    dbelf_image bss_info;
    memset(&bss_info, 0, sizeof(bss_info));
    CASE_CHECK("bss-flatten",
               dbelf_flatten(bss_elf, bss_file, &suite_limits, bss_out,
                             sizeof(bss_out), &bss_info) == DBELF_OK);
    CASE_CHECK("bss-length", bss_info.length == (size_t)UINT32_C(0x10080));
    CASE_CHECK("bss-load-address", bss_info.load_address == ELF_CASE_LOAD_ADDRESS);
    db_machine *bss_machine = NULL;
    db_machine *bss_program = NULL;
    CASE_CHECK("bss-create-elf", db_create(DB_ELF_PROFILE_ID, &bss_machine) == DB_OK);
    CASE_CHECK("bss-elf",
               db_load(bss_machine, bss_out, bss_info.length,
                       bss_info.load_address, bss_info.entry) == DB_OK);
    CASE_CHECK("bss-create-program",
               db_create(DB_PROGRAM_PROFILE_ID, &bss_program) == DB_OK);
    CASE_CHECK("bss-program",
               db_load(bss_program, bss_out, bss_info.length,
                       bss_info.load_address, bss_info.entry) ==
                   DB_INVALID_ARGUMENT);
    db_destroy(bss_machine);
    db_destroy(bss_program);

    /* Double load: two fresh ELF machines loading the same flat span are equal in
     * both machine state and loaded RAM. */
    static uint8_t flat_a[ELF_CASE_MAX_SPAN];
    static uint8_t flat_b[ELF_CASE_MAX_SPAN];
    dbelf_image info_a;
    dbelf_image info_b;
    memset(&info_a, 0, sizeof(info_a));
    memset(&info_b, 0, sizeof(info_b));
    CASE_CHECK("dl-flatten-a",
               dbelf_flatten(elf, elf_length, &suite_limits, flat_a, sizeof(flat_a),
                             &info_a) == DBELF_OK);
    CASE_CHECK("dl-flatten-b",
               dbelf_flatten(elf, elf_length, &suite_limits, flat_b, sizeof(flat_b),
                             &info_b) == DBELF_OK);
    CASE_CHECK("dl-same-bytes",
               info_a.length == info_b.length &&
                   memcmp(flat_a, flat_b, info_a.length) == 0);
    db_machine *machine_a = NULL;
    db_machine *machine_b = NULL;
    CASE_CHECK("dl-create-a", db_create(DB_ELF_PROFILE_ID, &machine_a) == DB_OK);
    CASE_CHECK("dl-create-b", db_create(DB_ELF_PROFILE_ID, &machine_b) == DB_OK);
    CASE_CHECK("dl-load-a",
               db_load(machine_a, flat_a, info_a.length, info_a.load_address,
                       info_a.entry) == DB_OK);
    CASE_CHECK("dl-load-b",
               db_load(machine_b, flat_b, info_b.length, info_b.load_address,
                       info_b.entry) == DB_OK);
    db_snapshot snap_a;
    db_snapshot snap_b;
    memset(&snap_a, 0, sizeof(snap_a));
    memset(&snap_b, 0, sizeof(snap_b));
    CASE_CHECK("dl-inspect-a", db_inspect(machine_a, &snap_a) == DB_OK);
    CASE_CHECK("dl-inspect-b", db_inspect(machine_b, &snap_b) == DB_OK);
    CASE_CHECK("dl-state-equal", snapshot_equal(&snap_a, &snap_b));
    static uint8_t ram_a[ELF_CASE_MAX_SPAN];
    static uint8_t ram_b[ELF_CASE_MAX_SPAN];
    CASE_CHECK("dl-read-a",
               db_read_memory(machine_a, info_a.load_address, ram_a,
                              info_a.length) == DB_OK);
    CASE_CHECK("dl-read-b",
               db_read_memory(machine_b, info_b.load_address, ram_b,
                              info_b.length) == DB_OK);
    CASE_CHECK("dl-ram-equal", memcmp(ram_a, ram_b, info_a.length) == 0);
    db_destroy(machine_a);
    db_destroy(machine_b);
    return 0;
}

static const struct {
    const char *name;
    int (*run)(void);
} groups[] = {
    {"flat", group_flat},
    {"refusals", group_refusals},
    {"positives", group_positives},
    {"sweep", group_sweep},
    {"load", group_load},
    {"elf_profile", group_elf_profile},
};

int main(int argc, char **argv) {
    const char *only = NULL;
    if (argc == 3 && strcmp(argv[1], "--group") == 0) {
        only = argv[2];
    } else if (argc != 1) {
        (void)fprintf(stderr, "usage: %s [--group NAME]\n", argv[0]);
        return 2;
    }

    unsigned total = 0U;
    for (size_t i = 0U; i < ARRAY_COUNT(groups); ++i) {
        if (only != NULL && strcmp(only, groups[i].name) != 0) continue;
        current_group = groups[i].name;
        checks = 0U;
        if (groups[i].run() != 0) return 1;
        (void)printf("GROUP %s pass checks=%u\n", groups[i].name, checks);
        total += checks;
    }
    if (only != NULL && total == 0U) {
        (void)fprintf(stderr, "unknown group: %s\n", only);
        return 2;
    }
    if (only == NULL)
        (void)printf("PASS: elf_loader_state groups=%zu checks=%u\n", ARRAY_COUNT(groups), total);
    return 0;
}
