/* Installed public-SDK consumer for the direct-load ELF profile.
 *
 * Positive mode flattens the toolchain-built guest.elf, loads it under
 * DB_ELF_PROFILE_ID, and loads the objcopy-produced guest.bin into a second
 * machine. It hashes both machine states and the loaded RAM span and prints one
 * PASS line only when the two hashes are equal.
 *
 * Malformed modes load the valid flat image first (so "untouched" is not
 * vacuous), snapshot and hash the machine, feed the mutated bytes to the pure
 * dbelf_flatten, and require the documented refusal reason with the machine
 * byte-identical before and after the call. */
#include <dreamblast/dreamblast.h>
#include <dreamblast_elf.h>

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The retained guest.elf is 804 bytes; this bound only rejects an oversized or
 * growing input. The flat image is bounded by the profile window. */
#define ELF_FILE_MAX UINT32_C(1048576)
#define HASH_OFFSET UINT64_C(1469598103934665603)
#define HASH_PRIME UINT64_C(1099511628211)

_Static_assert(DB_API_REVISION == 10U, "Expected experimental source API revision 10");
_Static_assert(DB_ELF_IMAGE_MAX == UINT32_C(131072), "Expected the 128 KiB ELF profile window");

static int fail(const char *reason) {
    (void)printf("FAIL: elf_consumer %s\n", reason);
    return 1;
}

/* Read at most capacity bytes from a regular file. One extra byte is requested
 * so an oversized input is refused rather than silently truncated. */
static int read_bounded(const char *path, uint8_t *out, size_t capacity, size_t *length) {
    FILE *file;
    size_t got;
    int io_error, close_error;
    if (path == NULL || out == NULL || length == NULL) return 0;
    file = fopen(path, "rb");
    if (file == NULL) return 0;
    got = fread(out, 1U, capacity + 1U, file);
    io_error = ferror(file);
    close_error = fclose(file);
    if (io_error != 0 || close_error != 0 || got > capacity) return 0;
    *length = got;
    return 1;
}

static uint64_t mix_byte(uint64_t hash, uint8_t value) {
    return (hash ^ (uint64_t)value) * HASH_PRIME;
}

static uint64_t mix_u32(uint64_t hash, uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i) hash = mix_byte(hash, (uint8_t)(value >> (8U * i)));
    return hash;
}

static uint64_t mix_u64(uint64_t hash, uint64_t value) {
    for (unsigned i = 0U; i < 8U; ++i) hash = mix_byte(hash, (uint8_t)(value >> (8U * i)));
    return hash;
}

/* Deterministic FNV-1a over the snapshot fields and the loaded RAM span. */
static int state_hash(db_machine *machine, uint32_t address, size_t span, uint64_t *out) {
    db_snapshot snapshot;
    uint8_t *ram;
    uint64_t hash = HASH_OFFSET;
    if (db_inspect(machine, &snapshot) != DB_OK) return 0;
    for (unsigned i = 0U; i < 16U; ++i) hash = mix_u32(hash, snapshot.gpr[i]);
    hash = mix_u32(hash, snapshot.pc);
    hash = mix_u32(hash, snapshot.loaded);
    hash = mix_u64(hash, snapshot.retired);
    hash = mix_u32(hash, snapshot.pending_branch);
    hash = mix_u32(hash, snapshot.branch_target);
    hash = mix_u32(hash, snapshot.t);
    ram = malloc(span == 0U ? 1U : span);
    if (ram == NULL) return 0;
    if (db_read_memory(machine, address, ram, span) != DB_OK) {
        free(ram);
        return 0;
    }
    for (size_t i = 0U; i < span; ++i) hash = mix_byte(hash, ram[i]);
    free(ram);
    *out = hash;
    return 1;
}

static int snapshot_equal(const db_snapshot *a, const db_snapshot *b) {
    for (unsigned i = 0U; i < 16U; ++i) {
        if (a->gpr[i] != b->gpr[i]) return 0;
    }
    return a->pc == b->pc && a->loaded == b->loaded && a->retired == b->retired &&
           a->pending_branch == b->pending_branch && a->branch_target == b->branch_target &&
           a->t == b->t;
}

static int limits_for_elf(dbelf_limits *limits) {
    db_profile profile;
    if (db_get_profile(DB_ELF_PROFILE_ID, &profile) != DB_OK) return 0;
    limits->ram_base = profile.ram_base;
    limits->ram_size = profile.ram_size;
    limits->image_max = profile.image_max;
    return 1;
}

static int positive(const char *elf_path, const char *flat_path) {
    dbelf_limits limits;
    uint8_t *elf_bytes = NULL, *flat_out = NULL, *bin_bytes = NULL;
    size_t elf_length = 0U, bin_length = 0U, span;
    dbelf_image info;
    db_machine *flat_machine = NULL, *elf_machine = NULL;
    uint64_t flat_hash = 0U, elf_hash = 0U;

    if (!limits_for_elf(&limits)) return fail("profile");
    elf_bytes = malloc((size_t)ELF_FILE_MAX + 1U);
    flat_out = malloc((size_t)DB_ELF_IMAGE_MAX);
    bin_bytes = malloc((size_t)DB_ELF_IMAGE_MAX + 1U);
    if (elf_bytes == NULL || flat_out == NULL || bin_bytes == NULL) return fail("allocation");
    if (!read_bounded(elf_path, elf_bytes, (size_t)ELF_FILE_MAX, &elf_length) || elf_length == 0U)
        return fail("elf-read");
    if (!read_bounded(flat_path, bin_bytes, (size_t)DB_ELF_IMAGE_MAX, &bin_length) || bin_length == 0U)
        return fail("flat-read");

    memset(&info, 0, sizeof(info));
    if (dbelf_flatten(elf_bytes, elf_length, &limits, flat_out, (size_t)DB_ELF_IMAGE_MAX, &info) !=
        DBELF_OK)
        return fail("flatten");
    if (db_create(DB_ELF_PROFILE_ID, &flat_machine) != DB_OK ||
        db_create(DB_ELF_PROFILE_ID, &elf_machine) != DB_OK)
        return fail("create");
    if (db_load(flat_machine, bin_bytes, bin_length, info.load_address, info.entry) != DB_OK)
        return fail("flat-load");
    if (db_load(elf_machine, flat_out, info.length, info.load_address, info.entry) != DB_OK)
        return fail("elf-load");

    span = info.length > bin_length ? info.length : bin_length;
    if (!state_hash(flat_machine, info.load_address, span, &flat_hash) ||
        !state_hash(elf_machine, info.load_address, span, &elf_hash))
        return fail("hash");
    db_destroy(flat_machine);
    db_destroy(elf_machine);
    free(elf_bytes);
    free(flat_out);
    free(bin_bytes);
    if (flat_hash != elf_hash) return fail("mismatch");
    (void)printf("PASS: elf_consumer flat=%016" PRIx64 " elf=%016" PRIx64 " equal=1\n", flat_hash,
                 elf_hash);
    return 0;
}

static int malformed(const char *elf_path, const char *flat_path, dbelf_reason expected) {
    dbelf_limits limits;
    uint8_t *elf_bytes = NULL, *bin_bytes = NULL, *scratch = NULL;
    size_t elf_length = 0U, bin_length = 0U;
    dbelf_image info;
    db_machine *machine = NULL;
    db_snapshot before, after;
    uint64_t ram_before = 0U, ram_after = 0U;
    const char *name;
    dbelf_status status;

    if (!limits_for_elf(&limits)) return fail("profile");
    elf_bytes = malloc((size_t)ELF_FILE_MAX + 1U);
    bin_bytes = malloc((size_t)DB_ELF_IMAGE_MAX + 1U);
    scratch = malloc((size_t)DB_ELF_IMAGE_MAX);
    if (elf_bytes == NULL || bin_bytes == NULL || scratch == NULL) return fail("allocation");
    if (!read_bounded(elf_path, elf_bytes, (size_t)ELF_FILE_MAX, &elf_length) || elf_length == 0U)
        return fail("elf-read");
    if (!read_bounded(flat_path, bin_bytes, (size_t)DB_ELF_IMAGE_MAX, &bin_length) || bin_length == 0U)
        return fail("flat-read");

    if (db_create(DB_ELF_PROFILE_ID, &machine) != DB_OK) return fail("create");
    if (db_load(machine, bin_bytes, bin_length, DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) != DB_OK)
        return fail("flat-load");
    if (db_inspect(machine, &before) != DB_OK) return fail("inspect");
    if (!state_hash(machine, DB_PROGRAM_ENTRY, (size_t)DB_ELF_IMAGE_MAX, &ram_before))
        return fail("hash");

    memset(&info, 0, sizeof(info));
    status = dbelf_flatten(elf_bytes, elf_length, &limits, scratch, (size_t)DB_ELF_IMAGE_MAX, &info);
    if (status != DBELF_REFUSED || info.reason != expected) return fail("unexpected-result");
    name = dbelf_reason_name(info.reason);

    if (db_inspect(machine, &after) != DB_OK) return fail("inspect");
    if (!state_hash(machine, DB_PROGRAM_ENTRY, (size_t)DB_ELF_IMAGE_MAX, &ram_after))
        return fail("hash");
    if (!snapshot_equal(&before, &after) || ram_before != ram_after) return fail("state-changed");

    db_destroy(machine);
    free(elf_bytes);
    free(bin_bytes);
    free(scratch);
    (void)printf("PASS: elf_consumer malformed %s state=unchanged\n", name);
    return 0;
}

int main(int argc, char **argv) {
    const char *elf_path, *flat_path, *mode;
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        fputs("Dreamblast runtime identity mismatch\n", stderr);
        return 73;
    }
    if (argc != 4) return fail("arguments");
    elf_path = argv[1];
    flat_path = argv[2];
    mode = argv[3];
    if (strcmp(mode, "positive") == 0) return positive(elf_path, flat_path);
    if (strcmp(mode, "bad-magic") == 0) return malformed(elf_path, flat_path, DBELF_BAD_MAGIC);
    if (strcmp(mode, "bad-phdr-table") == 0)
        return malformed(elf_path, flat_path, DBELF_BAD_PHDR_TABLE);
    return fail("unknown-mode");
}
