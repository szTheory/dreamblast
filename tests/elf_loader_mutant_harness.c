/* Loader-only mutant harness. It builds one synthesized case per group from the
 * shared test-only fixture header, calls dbelf_flatten and reports the first
 * wrong result as `FAIL group=<g> case=<id>`. It holds no oracle of its own and
 * links only the loader sources, so the mutation lane never compiles the Core, includes
 * a private Core header or pays the sanitizer budget. A refusal case canaries the
 * output buffer and requires it byte-for-byte unchanged. */
#include "dreamblast_elf.h"
#include "elf_loader_cases.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define CASE_FILE_BYTES 1024U
#define CASE_CANARY UINT8_C(0xA5)

static const dbelf_limits harness_limits = {
    UINT32_C(0x8c000000), UINT32_C(0x01000000), UINT32_C(0x00020000)
};
static const char *current_group = "none";
static const char *current_case = "none";

static int wrong(const char *detail) {
    (void)fprintf(stderr, "FAIL group=%s case=%s %s:%d: %s\n", current_group,
                  current_case, __FILE__, __LINE__, detail);
    return 1;
}

static int buffer_is_canary(const uint8_t *buffer, size_t length) {
    for (size_t i = 0U; i < length; ++i)
        if (buffer[i] != CASE_CANARY) return 0;
    return 1;
}

static int check_refusal(const char *case_id, const uint8_t *file,
                         size_t length, dbelf_reason reason, uint32_t offset) {
    current_case = case_id;
    if (length == 0U) return wrong("build");
    uint8_t out[ELF_CASE_SCRATCH_BYTES];
    memset(out, CASE_CANARY, sizeof(out));
    dbelf_image info;
    memset(&info, 0, sizeof(info));
    const dbelf_status status =
        dbelf_flatten(file, length, &harness_limits, out, sizeof(out), &info);
    if (status != DBELF_REFUSED) return wrong("status");
    if (info.reason != reason) return wrong("reason");
    if (info.reason_file_offset != offset) return wrong("offset");
    if (!buffer_is_canary(out, sizeof(out))) return wrong("canary");
    return 0;
}

static int check_ok(const char *case_id, const uint8_t *file, size_t length,
                    size_t expected_length) {
    current_case = case_id;
    if (length == 0U) return wrong("build");
    uint8_t out[ELF_CASE_SCRATCH_BYTES];
    memset(out, CASE_CANARY, sizeof(out));
    dbelf_image info;
    memset(&info, 0, sizeof(info));
    const dbelf_status status =
        dbelf_flatten(file, length, &harness_limits, out, sizeof(out), &info);
    if (status != DBELF_OK) return wrong("status");
    if (info.reason != DBELF_NONE) return wrong("reason");
    if (info.reason_file_offset != 0U) return wrong("offset");
    if (info.length != expected_length) return wrong("length");
    return 0;
}

/* A garbage section-header table is never read: the image still loads. */
static int group_header(void) {
    static uint8_t file[CASE_FILE_BYTES];
    memset(file, 0, sizeof(file));
    const size_t length = elf_case_p_garbage_sections(file, sizeof(file));
    return check_ok("garbage-sections", file, length,
                    (size_t)ELF_CASE_IMAGE_LENGTH);
}

/* One program header above the enforced count is refused, not parsed; a header
 * table that starts at the file end is refused as well. */
static int group_table(void) {
    static uint8_t file[CASE_FILE_BYTES];
    static const elf_patch phnum_patch[] = {{44U, 2U, UINT32_C(17)}};
    const size_t table_end =
        (size_t)ELF_CASE_EHDR_BYTES + 17U * (size_t)ELF_CASE_PHDR_BYTES;
    memset(file, 0, sizeof(file));
    size_t length = elf_case_build_single(file, sizeof(file), phnum_patch, 1U,
                                          table_end);
    if (check_refusal("phnum-max-plus-one", file, length, DBELF_BAD_PHNUM, 44U) !=
        0)
        return 1;
    static const elf_patch phoff_patch[] = {
        {28U, 4U, (uint32_t)ELF_CASE_FILE_BYTES}
    };
    memset(file, 0, sizeof(file));
    length = elf_case_build_single(file, sizeof(file), phoff_patch, 1U, 0U);
    return check_refusal("phoff-eq-length", file, length, DBELF_BAD_PHDR_TABLE,
                         28U);
}

/* Three segment-policy refusals, in the order the parser checks them. */
static int group_segment(void) {
    static uint8_t file[CASE_FILE_BYTES];
    static const elf_patch filesz_gt[] = {
        {68U, 4U, UINT32_C(25)}, {72U, 4U, UINT32_C(24)}
    };
    memset(file, 0, sizeof(file));
    size_t length = elf_case_build_single(file, sizeof(file), filesz_gt, 2U, 0U);
    if (check_refusal("filesz-gt-memsz", file, length, DBELF_FILESZ_GT_MEMSZ,
                      52U) != 0)
        return 1;
    static const elf_patch bounds[] = {
        {56U, 4U, UINT32_C(0xffffffff)}, {68U, 4U, UINT32_C(2)}
    };
    memset(file, 0, sizeof(file));
    length = elf_case_build_single(file, sizeof(file), bounds, 2U, 0U);
    if (check_refusal("segment-file-bounds", file, length,
                      DBELF_SEGMENT_FILE_BOUNDS, 52U) != 0)
        return 1;
    static const elf_patch reserved[] = {
        {60U, 4U, UINT32_C(0x8c000000)}, {64U, 4U, UINT32_C(0x8c000000)}
    };
    memset(file, 0, sizeof(file));
    length = elf_case_build_single(file, sizeof(file), reserved, 2U, 0U);
    return check_refusal("reserved-region", file, length, DBELF_RESERVED_REGION,
                         52U);
}

/* The accepted single-segment image: the span is its end minus its start. */
static int group_arithmetic(void) {
    static uint8_t file[CASE_FILE_BYTES];
    memset(file, 0, sizeof(file));
    const size_t length = elf_case_build_valid(file, sizeof(file));
    return check_ok("single", file, length, (size_t)ELF_CASE_IMAGE_LENGTH);
}

/* One overlap in file bytes and one only in a BSS tail. */
static int group_overlap(void) {
    static uint8_t file[CASE_FILE_BYTES];
    static const elf_seg_spec identical = {
        0x98U, 0x8c010000U, 0x8c010000U, 24U, 24U, 5U, 4U
    };
    memset(file, 0, sizeof(file));
    size_t length = elf_case_build_pair(file, sizeof(file), &identical,
                                        ELF_CASE_ENTRY);
    if (check_refusal("file-overlap", file, length, DBELF_SEGMENT_OVERLAP, 84U) !=
        0)
        return 1;
    static const elf_seg_spec bss_tail = {
        0x98U, 0x8c010018U, 0x8c010018U, 24U, 24U, 5U, 4U
    };
    static const elf_patch grow_first[] = {{72U, 4U, UINT32_C(48)}};
    memset(file, 0, sizeof(file));
    length = elf_case_build_pair(file, sizeof(file), &bss_tail, ELF_CASE_ENTRY);
    if (length != 0U)
        (void)elf_case_apply_patches(file, length, grow_first, 1U);
    return check_refusal("bss-tail", file, length, DBELF_SEGMENT_OVERLAP, 84U);
}

/* The entry must lie in file bytes of an executable segment. */
static int group_entry(void) {
    static uint8_t file[CASE_FILE_BYTES];
    static const elf_patch bss_entry[] = {
        {24U, 4U, UINT32_C(0x8c010020)}, {72U, 4U, UINT32_C(48)}
    };
    memset(file, 0, sizeof(file));
    size_t length = elf_case_build_single(file, sizeof(file), bss_entry, 2U, 0U);
    if (check_refusal("entry-in-bss", file, length, DBELF_ENTRY_OUTSIDE, 24U) != 0)
        return 1;
    static const elf_patch non_exec[] = {{76U, 4U, UINT32_C(4)}};
    memset(file, 0, sizeof(file));
    length = elf_case_build_single(file, sizeof(file), non_exec, 1U, 0U);
    return check_refusal("non-exec", file, length, DBELF_ENTRY_OUTSIDE, 24U);
}

/* Virtual address equals physical address, and both are even. */
static int group_address(void) {
    static uint8_t file[CASE_FILE_BYTES];
    static const elf_patch paddr[] = {{64U, 4U, UINT32_C(0x8c00f000)}};
    memset(file, 0, sizeof(file));
    size_t length = elf_case_build_single(file, sizeof(file), paddr, 1U, 0U);
    if (check_refusal("paddr-mismatch", file, length,
                      DBELF_VADDR_PADDR_MISMATCH, 52U) != 0)
        return 1;
    static const elf_patch odd[] = {
        {60U, 4U, UINT32_C(0x8c010001)}, {64U, 4U, UINT32_C(0x8c010001)}
    };
    memset(file, 0, sizeof(file));
    length = elf_case_build_single(file, sizeof(file), odd, 2U, 0U);
    return check_refusal("odd-vaddr", file, length, DBELF_ODD_ADDRESS_OR_LENGTH,
                         52U);
}

/* A span above the caller's image cap is refused before any zero-fill. */
static int group_capacity(void) {
    static uint8_t file[CASE_FILE_BYTES];
    static const elf_seg_spec far = {
        0x98U, 0x8c040000U, 0x8c040000U, 24U, 24U, 4U, 4U
    };
    memset(file, 0, sizeof(file));
    const size_t length =
        elf_case_build_pair(file, sizeof(file), &far, ELF_CASE_ENTRY);
    return check_refusal("far-span", file, length, DBELF_SPAN_TOO_LARGE, 0U);
}

static const struct {
    const char *name;
    int (*run)(void);
} groups[] = {
    {"header", group_header}, {"table", group_table},
    {"segment", group_segment}, {"arithmetic", group_arithmetic},
    {"overlap", group_overlap}, {"entry", group_entry},
    {"address", group_address}, {"capacity", group_capacity},
};

int main(int argc, char **argv) {
    const char *only = NULL;
    if (argc == 3 && strcmp(argv[1], "--group") == 0) {
        only = argv[2];
    } else if (argc != 1) {
        (void)fprintf(stderr, "usage: %s [--group NAME]\n", argv[0]);
        return 2;
    }

    unsigned ran = 0U;
    for (size_t i = 0U; i < ARRAY_COUNT(groups); ++i) {
        if (only != NULL && strcmp(only, groups[i].name) != 0) continue;
        current_group = groups[i].name;
        if (groups[i].run() != 0) return 1;
        ++ran;
    }
    if (only != NULL && ran == 0U) {
        (void)fprintf(stderr, "unknown group: %s\n", only);
        return 2;
    }
    if (only == NULL)
        (void)printf("PASS: elf_mutation_lane_harness groups=%zu cases=%u\n",
                     ARRAY_COUNT(groups), 14U);
    return 0;
}
