#ifndef ELF_LOADER_CASES_H
#define ELF_LOADER_CASES_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "dreamblast_elf.h"

/* Test-only synthesized inputs. Every image is built at run time from constants
 * so no ELF or flat binary is committed; malformed inputs are byte mutations
 * applied by the suite. */
#define ELF_CASE_LOAD_ADDRESS UINT32_C(0x8c010000)
#define ELF_CASE_ENTRY UINT32_C(0x8c010000)
#define ELF_CASE_SEGMENTS 1U
#define ELF_CASE_FLAGS UINT32_C(0x0c)
#define ELF_CASE_FILE_OFFSET UINT32_C(0x80)
#define ELF_CASE_PAYLOAD_BYTES 24U
#define ELF_CASE_IMAGE_LENGTH 24U
#define ELF_CASE_FILE_BYTES (ELF_CASE_FILE_OFFSET + ELF_CASE_PAYLOAD_BYTES)
#define ELF_CASE_STORE_ADDRESS UINT32_C(0x8c020000)
#define ELF_CASE_COMPLETION UINT32_C(0x600d600d)
#define ELF_CASE_SCRATCH_BYTES 256U

#define ELF_CASE_EHDR_BYTES 52U
#define ELF_CASE_PHDR_BYTES 32U
#define ELF_CASE_TABLE_END (ELF_CASE_EHDR_BYTES + 2U * ELF_CASE_PHDR_BYTES)
#define ELF_CASE_PAIR_DEFAULT_END (0x98U + 24U)
#define ELF_CASE_TRAILING_BYTES 48U
#define ELF_CASE_SWEEP_FILE_BYTES (ELF_CASE_FILE_BYTES + ELF_CASE_TRAILING_BYTES)
/* Largest span the synthetic 128 KiB limits accept, and the modulus used for a
 * too-large input (image_max 0x20000 plus 0x10000 slack plus one byte). */
#define ELF_CASE_MAX_SPAN 0x20000U
#define ELF_CASE_LARGE_FILE_BYTES 0x30001U
#define ELF_CASE_MAX_FILE_BYTES 0x30010U
#define ELF_CASE_PATCH_MAX 8U

static inline void elf_case_put16(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)(value & UINT16_C(0xff));
    p[1] = (uint8_t)(value >> 8);
}

static inline void elf_case_put32(uint8_t *p, uint32_t value) {
    p[0] = (uint8_t)(value & UINT32_C(0xff));
    p[1] = (uint8_t)((value >> 8) & UINT32_C(0xff));
    p[2] = (uint8_t)((value >> 16) & UINT32_C(0xff));
    p[3] = (uint8_t)(value >> 24);
}

/* The 24-byte SH-4 payload: store a completion word and return through PR. */
static inline void elf_case_write_code(uint8_t *code) {
    elf_case_put16(code + 0x00U, UINT16_C(0xd103)); /* mov.l .+12,r1 */
    elf_case_put16(code + 0x02U, UINT16_C(0xd204)); /* mov.l .+16,r2 */
    elf_case_put16(code + 0x04U, UINT16_C(0x2122)); /* mov.l r2,@r1 */
    elf_case_put16(code + 0x06U, UINT16_C(0x000b)); /* rts */
    elf_case_put16(code + 0x08U, UINT16_C(0x0009)); /* nop (delay slot) */
    elf_case_put32(code + 0x10U, ELF_CASE_STORE_ADDRESS);
    elf_case_put32(code + 0x14U, ELF_CASE_COMPLETION);
}

static inline void elf_case_write_header(uint8_t *buffer, uint32_t entry,
                                         uint16_t phnum) {
    elf_case_put16(buffer + 16U, UINT16_C(2));  /* ET_EXEC */
    elf_case_put16(buffer + 18U, UINT16_C(42)); /* EM_SH */
    elf_case_put32(buffer + 20U, UINT32_C(1));  /* e_version */
    elf_case_put32(buffer + 24U, entry);
    elf_case_put32(buffer + 28U, UINT32_C(52)); /* e_phoff */
    elf_case_put32(buffer + 32U, UINT32_C(0));  /* unused by the loader */
    elf_case_put32(buffer + 36U, ELF_CASE_FLAGS);
    elf_case_put16(buffer + 40U, UINT16_C(52)); /* e_ehsize */
    elf_case_put16(buffer + 42U, UINT16_C(32)); /* e_phentsize */
    elf_case_put16(buffer + 44U, phnum);
    elf_case_put16(buffer + 46U, UINT16_C(0));  /* unused by the loader */
    elf_case_put16(buffer + 48U, UINT16_C(0));
    elf_case_put16(buffer + 50U, UINT16_C(0));
}

/* One ELF32 little-endian ET_EXEC EM_SH image with a single executable
 * PT_LOAD. The payload stores a completion word and returns through PR, which
 * the program profile starts at its declared exit address. Returns the total
 * byte length, or 0 when the caller buffer is too small. */
static inline size_t elf_case_build_valid(uint8_t *buffer, size_t capacity) {
    if (buffer == NULL || capacity < (size_t)ELF_CASE_FILE_BYTES) return 0U;
    memset(buffer, 0, (size_t)ELF_CASE_FILE_BYTES);

    buffer[0] = UINT8_C(0x7f);
    buffer[1] = (uint8_t)'E';
    buffer[2] = (uint8_t)'L';
    buffer[3] = (uint8_t)'F';
    buffer[4] = UINT8_C(1); /* ELFCLASS32 */
    buffer[5] = UINT8_C(1); /* ELFDATA2LSB */
    buffer[6] = UINT8_C(1); /* EI_VERSION */
    elf_case_write_header(buffer, ELF_CASE_ENTRY, UINT16_C(1));

    uint8_t *phdr = buffer + 52U;
    elf_case_put32(phdr + 0U, UINT32_C(1)); /* PT_LOAD */
    elf_case_put32(phdr + 4U, ELF_CASE_FILE_OFFSET);
    elf_case_put32(phdr + 8U, ELF_CASE_LOAD_ADDRESS);
    elf_case_put32(phdr + 12U, ELF_CASE_LOAD_ADDRESS);
    elf_case_put32(phdr + 16U, ELF_CASE_PAYLOAD_BYTES);
    elf_case_put32(phdr + 20U, ELF_CASE_PAYLOAD_BYTES);
    elf_case_put32(phdr + 24U, UINT32_C(5)); /* PF_X | PF_R */
    elf_case_put32(phdr + 28U, UINT32_C(4)); /* power-of-two alignment */

    elf_case_write_code(buffer + ELF_CASE_FILE_OFFSET);
    return (size_t)ELF_CASE_FILE_BYTES;
}

/* A field write applied to a synthesized image after the base is built. */
typedef struct elf_patch {
    uint32_t offset;
    uint8_t width; /* 1, 2 or 4 */
    uint32_t value;
} elf_patch;

/* The second PT_LOAD of a two-segment image; the first stays the valid single
 * segment at ELF_CASE_LOAD_ADDRESS. */
typedef struct elf_seg_spec {
    uint32_t offset, vaddr, paddr, filesz, memsz, flags, align;
} elf_seg_spec;

static inline int elf_case_apply_patches(uint8_t *buffer, size_t length,
                                         const elf_patch *patches,
                                         size_t patch_count) {
    for (size_t i = 0U; i < patch_count; ++i) {
        const elf_patch *p = &patches[i];
        if ((size_t)p->offset + (size_t)p->width > length) return 0;
        if (p->width == 1U) buffer[p->offset] = (uint8_t)p->value;
        else if (p->width == 2U) elf_case_put16(buffer + p->offset, (uint16_t)p->value);
        else elf_case_put32(buffer + p->offset, p->value);
    }
    return 1;
}

/* Build the valid single-segment image, apply patches, then lengthen or shorten
 * the returned file to total_length (0 keeps the valid length). */
static inline size_t elf_case_build_single(uint8_t *buffer, size_t capacity,
                                           const elf_patch *patches,
                                           size_t patch_count,
                                           size_t total_length) {
    if (capacity < (size_t)ELF_CASE_FILE_BYTES) return 0U;
    const size_t base = elf_case_build_valid(buffer, capacity);
    if (base == 0U) return 0U;
    if (!elf_case_apply_patches(buffer, base, patches, patch_count)) return 0U;
    if (total_length == 0U) return base;
    if (capacity < total_length) return 0U;
    if (total_length > base) memset(buffer + base, 0, total_length - base);
    return total_length;
}

/* Build a two-segment image: the valid first segment plus one PT_LOAD described
 * by second, with the given entry. Trailing section-header bytes stay zero. */
static inline size_t elf_case_build_pair(uint8_t *buffer, size_t capacity,
                                         const elf_seg_spec *second,
                                         uint32_t entry) {
    if (buffer == NULL || second == NULL) return 0U;
    size_t total = (size_t)second->offset + (size_t)second->filesz;
    if (total < (size_t)ELF_CASE_PAIR_DEFAULT_END) total = (size_t)ELF_CASE_PAIR_DEFAULT_END;
    if (total < (size_t)ELF_CASE_TABLE_END) total = (size_t)ELF_CASE_TABLE_END;
    if (capacity < total) return 0U;
    memset(buffer, 0, total);

    buffer[0] = UINT8_C(0x7f);
    buffer[1] = (uint8_t)'E';
    buffer[2] = (uint8_t)'L';
    buffer[3] = (uint8_t)'F';
    buffer[4] = UINT8_C(1);
    buffer[5] = UINT8_C(1);
    buffer[6] = UINT8_C(1);
    elf_case_write_header(buffer, entry, UINT16_C(2));

    uint8_t *first = buffer + 52U;
    elf_case_put32(first + 0U, UINT32_C(1));
    elf_case_put32(first + 4U, ELF_CASE_FILE_OFFSET);
    elf_case_put32(first + 8U, ELF_CASE_LOAD_ADDRESS);
    elf_case_put32(first + 12U, ELF_CASE_LOAD_ADDRESS);
    elf_case_put32(first + 16U, ELF_CASE_PAYLOAD_BYTES);
    elf_case_put32(first + 20U, ELF_CASE_PAYLOAD_BYTES);
    elf_case_put32(first + 24U, UINT32_C(5));
    elf_case_put32(first + 28U, UINT32_C(4));

    uint8_t *phdr = buffer + 52U + ELF_CASE_PHDR_BYTES;
    elf_case_put32(phdr + 0U, UINT32_C(1));
    elf_case_put32(phdr + 4U, second->offset);
    elf_case_put32(phdr + 8U, second->vaddr);
    elf_case_put32(phdr + 12U, second->paddr);
    elf_case_put32(phdr + 16U, second->filesz);
    elf_case_put32(phdr + 20U, second->memsz);
    elf_case_put32(phdr + 24U, second->flags);
    elf_case_put32(phdr + 28U, second->align);

    elf_case_write_code(buffer + ELF_CASE_FILE_OFFSET);
    for (uint32_t i = 0U; i < second->filesz &&
         (size_t)second->offset + i < total; ++i)
        buffer[(size_t)second->offset + i] = (uint8_t)(UINT8_C(0x30) + i);
    return total;
}

/* ----- Refusal rows: the 24 non-NONE reasons plus two edge rows ----- */

typedef struct elf_refusal_case {
    const char *id;
    const char *name; /* expected dbelf_reason_name suffix */
    dbelf_reason reason;
    uint32_t file_offset;
    uint8_t pair;            /* 1 selects the two-segment base */
    uint8_t explicit_length; /* 1 overrides the file length */
    size_t length;
    const elf_patch *patches;
    size_t patch_count;
} elf_refusal_case;

static inline size_t elf_case_build_refusal(const elf_refusal_case *c,
                                            uint8_t *buffer, size_t capacity) {
    size_t base;
    if (c->pair != 0U) {
        static const elf_seg_spec second = {
            0x98U, 0x8c020000U, 0x8c020000U, 24U, 24U, 5U, 4U
        };
        base = elf_case_build_pair(buffer, capacity, &second, ELF_CASE_ENTRY);
    } else {
        base = elf_case_build_valid(buffer, capacity);
    }
    if (base == 0U) return 0U;
    if (!elf_case_apply_patches(buffer, base, c->patches, c->patch_count)) return 0U;
    size_t total = c->explicit_length != 0U ? c->length : base;
    if (total == 0U) return 0U;
    if (capacity < total) return 0U;
    if (total > base) memset(buffer + base, 0, total - base);
    return total;
}

static const elf_patch elf_case_patch_magic[] = {{0U, 1U, UINT32_C(0x00)}};
static const elf_patch elf_case_patch_class[] = {{4U, 1U, UINT32_C(0x00)}};
static const elf_patch elf_case_patch_endian[] = {{5U, 1U, UINT32_C(0x00)}};
static const elf_patch elf_case_patch_version[] = {{6U, 1U, UINT32_C(0x00)}};
static const elf_patch elf_case_patch_type[] = {{16U, 2U, UINT32_C(3)}};
static const elf_patch elf_case_patch_machine[] = {{18U, 2U, UINT32_C(8)}};
static const elf_patch elf_case_patch_ehsize[] = {{40U, 2U, UINT32_C(53)}};
static const elf_patch elf_case_patch_phentsize[] = {{42U, 2U, UINT32_C(33)}};
static const elf_patch elf_case_patch_phnum[] = {{44U, 2U, UINT32_C(0)}};
static const elf_patch elf_case_patch_flags[] = {{36U, 4U, UINT32_C(0x10c)}};
static const elf_patch elf_case_patch_phoff_wrap[] = {{28U, 4U, UINT32_C(0xffffffff)}};
static const elf_patch elf_case_patch_phoff_end[] = {{28U, 4U, (uint32_t)ELF_CASE_FILE_BYTES}};
static const elf_patch elf_case_patch_dynamic[] = {{52U, 4U, UINT32_C(2)}};
static const elf_patch elf_case_patch_offset_wrap[] = {
    {56U, 4U, UINT32_C(0xffffffff)}, {68U, 4U, UINT32_C(2)}
};
static const elf_patch elf_case_patch_filesz_past_end[] = {
    {56U, 4U, UINT32_C(0x88)}, {68U, 4U, UINT32_C(17)}
};
static const elf_patch elf_case_patch_filesz_gt_memsz[] = {
    {68U, 4U, UINT32_C(25)}, {72U, 4U, UINT32_C(24)}
};
static const elf_patch elf_case_patch_outside_ram[] = {
    {60U, 4U, UINT32_C(0x8b000000)}, {64U, 4U, UINT32_C(0x8b000000)}
};
static const elf_patch elf_case_patch_reserved[] = {
    {60U, 4U, UINT32_C(0x8c000000)}, {64U, 4U, UINT32_C(0x8c000000)}
};
static const elf_patch elf_case_patch_overlap[] = {
    {92U, 4U, UINT32_C(0x8c010000)}, {96U, 4U, UINT32_C(0x8c010000)}
};
static const elf_patch elf_case_patch_far_span[] = {
    {92U, 4U, UINT32_C(0x8c050000)}, {96U, 4U, UINT32_C(0x8c050000)}
};
static const elf_patch elf_case_patch_odd_vaddr[] = {
    {60U, 4U, UINT32_C(0x8c010001)}, {64U, 4U, UINT32_C(0x8c010001)}
};
/* The entry field alone is odd: the address is inside the executable segment's
 * file bytes, so only the dedicated entry-even refusal can catch it. */
static const elf_patch elf_case_patch_odd_entry[] = {{24U, 4U, UINT32_C(0x8c010001)}};
static const elf_patch elf_case_patch_entry_outside[] = {{24U, 4U, UINT32_C(0x8c020000)}};
static const elf_patch elf_case_patch_not_load[] = {{52U, 4U, UINT32_C(0)}};
static const elf_patch elf_case_patch_paddr[] = {{64U, 4U, UINT32_C(0x8c010010)}};

/* 24 reasons exactly once (the ODD_ADDRESS_OR_LENGTH row also asserts the
 * entry-field case), then the two edge rows (BAD_PHDR_TABLE at the file end and
 * SEGMENT_FILE_BOUNDS where filesz = length - offset + 1). */
static const elf_refusal_case elf_case_refusal_rows[] = {
    {"too-small", "too_small", DBELF_TOO_SMALL, 51U, 0U, 1U, 51U, NULL, 0U},
    {"too-large", "too_large", DBELF_TOO_LARGE, (uint32_t)ELF_CASE_LARGE_FILE_BYTES,
     0U, 1U, (size_t)ELF_CASE_LARGE_FILE_BYTES, NULL, 0U},
    {"bad-magic", "bad_magic", DBELF_BAD_MAGIC, 0U, 0U, 0U, 0U,
     elf_case_patch_magic, 1U},
    {"bad-class", "bad_class", DBELF_BAD_CLASS, 4U, 0U, 0U, 0U,
     elf_case_patch_class, 1U},
    {"bad-endian", "bad_endian", DBELF_BAD_ENDIAN, 5U, 0U, 0U, 0U,
     elf_case_patch_endian, 1U},
    {"bad-type", "bad_type", DBELF_BAD_TYPE, 16U, 0U, 0U, 0U,
     elf_case_patch_type, 1U},
    {"bad-machine", "bad_machine", DBELF_BAD_MACHINE, 18U, 0U, 0U, 0U,
     elf_case_patch_machine, 1U},
    {"bad-version", "bad_version", DBELF_BAD_VERSION, 6U, 0U, 0U, 0U,
     elf_case_patch_version, 1U},
    {"bad-ehsize", "bad_ehsize", DBELF_BAD_EHSIZE, 40U, 0U, 0U, 0U,
     elf_case_patch_ehsize, 1U},
    {"bad-phentsize", "bad_phentsize", DBELF_BAD_PHENTSIZE, 42U, 0U, 0U, 0U,
     elf_case_patch_phentsize, 1U},
    {"bad-phnum", "bad_phnum", DBELF_BAD_PHNUM, 44U, 0U, 0U, 0U,
     elf_case_patch_phnum, 1U},
    {"unsupported-flags", "unsupported_flags", DBELF_UNSUPPORTED_FLAGS, 36U,
     0U, 0U, 0U, elf_case_patch_flags, 1U},
    {"bad-phdr-table", "bad_phdr_table", DBELF_BAD_PHDR_TABLE, 28U, 0U, 0U, 0U,
     elf_case_patch_phoff_wrap, 1U},
    {"unsupported-segment", "unsupported_segment", DBELF_UNSUPPORTED_SEGMENT, 52U,
     0U, 0U, 0U, elf_case_patch_dynamic, 1U},
    {"segment-file-bounds", "segment_file_bounds", DBELF_SEGMENT_FILE_BOUNDS, 52U,
     0U, 0U, 0U, elf_case_patch_offset_wrap, 2U},
    {"filesz-gt-memsz", "filesz_gt_memsz", DBELF_FILESZ_GT_MEMSZ, 52U, 0U, 0U,
     0U, elf_case_patch_filesz_gt_memsz, 2U},
    {"outside-ram", "outside_ram", DBELF_OUTSIDE_RAM, 52U, 0U, 0U, 0U,
     elf_case_patch_outside_ram, 2U},
    {"reserved-region", "reserved_region", DBELF_RESERVED_REGION, 52U, 0U, 0U,
     0U, elf_case_patch_reserved, 2U},
    {"segment-overlap", "segment_overlap", DBELF_SEGMENT_OVERLAP, 84U, 1U, 0U,
     0U, elf_case_patch_overlap, 2U},
    {"span-too-large", "span_too_large", DBELF_SPAN_TOO_LARGE, 0U, 1U, 0U, 0U,
     elf_case_patch_far_span, 2U},
    {"odd-address", "odd_address_or_length", DBELF_ODD_ADDRESS_OR_LENGTH, 52U,
     0U, 0U, 0U, elf_case_patch_odd_vaddr, 2U},
    {"entry-outside", "entry_outside", DBELF_ENTRY_OUTSIDE, 24U, 0U, 0U, 0U,
     elf_case_patch_entry_outside, 1U},
    {"no-load-segment", "no_load_segment", DBELF_NO_LOAD_SEGMENT, 44U, 0U, 0U,
     0U, elf_case_patch_not_load, 1U},
    {"vaddr-paddr", "vaddr_paddr_mismatch", DBELF_VADDR_PADDR_MISMATCH, 52U,
     0U, 0U, 0U, elf_case_patch_paddr, 1U},
    /* Edge rows below this line. */
    {"bad-phdr-table-end", "bad_phdr_table", DBELF_BAD_PHDR_TABLE, 28U, 0U, 0U,
     0U, elf_case_patch_phoff_end, 1U},
    {"segment-file-bounds-end", "segment_file_bounds", DBELF_SEGMENT_FILE_BOUNDS,
     52U, 0U, 0U, 0U, elf_case_patch_filesz_past_end, 2U}
};
#define ELF_CASE_REFUSAL_COUNT \
    (sizeof(elf_case_refusal_rows) / sizeof((elf_case_refusal_rows)[0]))

/* ----- Positive rows: ten accepted shapes ----- */

typedef struct elf_positive_case {
    const char *id;
    size_t (*build)(uint8_t *buffer, size_t capacity);
    uint32_t load_address, entry, segments, flags;
    size_t length;
    size_t capacity; /* 0 selects the caller's buffer size */
} elf_positive_case;

static inline size_t elf_case_p_single(uint8_t *b, size_t c) {
    return elf_case_build_valid(b, c);
}

static inline size_t elf_case_p_bss(uint8_t *b, size_t c) {
    static const elf_patch patches[] = {{72U, 4U, UINT32_C(48)}};
    return elf_case_build_single(b, c, patches, 1U, 0U);
}

static inline size_t elf_case_p_garbage_sections(uint8_t *b, size_t c) {
    /* e_shoff, e_shentsize, e_shnum and e_shstrndx are garbage: never read. */
    static const elf_patch patches[] = {
        {32U, 4U, UINT32_C(0xdeadbeef)}, {46U, 2U, UINT32_C(0xffff)},
        {48U, 2U, UINT32_C(0xffff)}, {50U, 2U, UINT32_C(0xffff)}
    };
    return elf_case_build_single(b, c, patches, 4U, 0U);
}

static inline size_t elf_case_p_page_aligned(uint8_t *b, size_t c) {
    static const elf_patch patches[] = {{80U, 4U, UINT32_C(0x1000)}};
    return elf_case_build_single(b, c, patches, 1U, 0U);
}

static inline size_t elf_case_p_entry_second(uint8_t *b, size_t c) {
    static const elf_seg_spec second = {
        0x98U, 0x8c020000U, 0x8c020000U, 24U, 24U, 5U, 4U
    };
    return elf_case_build_pair(b, c, &second, UINT32_C(0x8c020000));
}

static inline size_t elf_case_p_adjacent(uint8_t *b, size_t c) {
    static const elf_seg_spec second = {
        0x98U, 0x8c010018U, 0x8c010018U, 24U, 24U, 5U, 4U
    };
    return elf_case_build_pair(b, c, &second, ELF_CASE_ENTRY);
}

/* p_filesz == p_memsz == 23 makes the span odd, so the flattened length must
 * round up to 24 and the last byte stays zero-filled. */
static inline size_t elf_case_p_odd_filesz(uint8_t *b, size_t c) {
    static const elf_patch patches[] = {
        {68U, 4U, UINT32_C(23)}, {72U, 4U, UINT32_C(23)}
    };
    return elf_case_build_single(b, c, patches, 2U, 0U);
}

static inline size_t elf_case_p_far_apart(uint8_t *b, size_t c) {
    static const elf_seg_spec second = {
        0x98U, 0x8c018000U, 0x8c018000U, 24U, 24U, 4U, 4U
    };
    return elf_case_build_pair(b, c, &second, ELF_CASE_ENTRY);
}

static inline size_t elf_case_p_second_image(uint8_t *b, size_t c) {
    static const elf_patch patches[] = {
        {24U, 4U, UINT32_C(0x8c030000)}, {60U, 4U, UINT32_C(0x8c030000)},
        {64U, 4U, UINT32_C(0x8c030000)}
    };
    return elf_case_build_single(b, c, patches, 3U, 0U);
}

/* Standard-layout non-empty .bss: the valid 24-byte file-backed text at
 * ELF_CASE_LOAD_ADDRESS plus a filesz-0, memsz-0x80 PT_LOAD at 0x8C020000. The
 * 128-byte tail is unwritten, so the flattened span is 0x10080 (65,664) bytes:
 * larger than the 65,536-byte scene/program capacity and inside the ELF profile's
 * 131,072-byte window. */
static inline size_t elf_case_p_std_bss(uint8_t *b, size_t c) {
    static const elf_seg_spec second = {
        0x98U, 0x8c020000U, 0x8c020000U, 0U, 0x80U, 6U, 4U
    };
    return elf_case_build_pair(b, c, &second, ELF_CASE_ENTRY);
}

static const elf_positive_case elf_case_positive_rows[] = {
    {"single", elf_case_p_single, ELF_CASE_LOAD_ADDRESS, ELF_CASE_ENTRY, 1U,
     ELF_CASE_FLAGS, ELF_CASE_IMAGE_LENGTH, 0U},
    {"bss-tail", elf_case_p_bss, ELF_CASE_LOAD_ADDRESS, ELF_CASE_ENTRY, 1U,
     ELF_CASE_FLAGS, 48U, 0U},
    {"exact-capacity", elf_case_p_single, ELF_CASE_LOAD_ADDRESS, ELF_CASE_ENTRY,
     1U, ELF_CASE_FLAGS, ELF_CASE_IMAGE_LENGTH, ELF_CASE_IMAGE_LENGTH},
    {"garbage-sections", elf_case_p_garbage_sections, ELF_CASE_LOAD_ADDRESS,
     ELF_CASE_ENTRY, 1U, ELF_CASE_FLAGS, ELF_CASE_IMAGE_LENGTH, 0U},
    {"page-aligned", elf_case_p_page_aligned, ELF_CASE_LOAD_ADDRESS,
     ELF_CASE_ENTRY, 1U, ELF_CASE_FLAGS, ELF_CASE_IMAGE_LENGTH, 0U},
    {"entry-second", elf_case_p_entry_second, ELF_CASE_LOAD_ADDRESS,
     UINT32_C(0x8c020000), 2U, ELF_CASE_FLAGS, 0x10018U, 0U},
    {"adjacent", elf_case_p_adjacent, ELF_CASE_LOAD_ADDRESS, ELF_CASE_ENTRY, 2U,
     ELF_CASE_FLAGS, 48U, 0U},
    {"odd-filesz", elf_case_p_odd_filesz, ELF_CASE_LOAD_ADDRESS, ELF_CASE_ENTRY,
     1U, ELF_CASE_FLAGS, ELF_CASE_IMAGE_LENGTH, 0U},
    {"far-apart", elf_case_p_far_apart, ELF_CASE_LOAD_ADDRESS, ELF_CASE_ENTRY,
     2U, ELF_CASE_FLAGS, 0x8018U, 0U},
    {"second-image", elf_case_p_second_image, UINT32_C(0x8c030000),
     UINT32_C(0x8c030000), 1U, ELF_CASE_FLAGS, ELF_CASE_IMAGE_LENGTH, 0U}
};
#define ELF_CASE_POSITIVE_COUNT \
    (sizeof(elf_case_positive_rows) / sizeof((elf_case_positive_rows)[0]))

/* ----- Sweep fixtures ----- */

/* The truncation sweep file is the valid image with a garbage section-header
 * table (e_shoff, e_shentsize, e_shnum, e_shstrndx) and appended trailing bytes
 * the parser must never read. */
static inline size_t elf_case_build_sweep_file(uint8_t *buffer, size_t capacity) {
    if (capacity < (size_t)ELF_CASE_SWEEP_FILE_BYTES) return 0U;
    const size_t length = elf_case_build_valid(buffer, capacity);
    if (length == 0U) return 0U;
    static const elf_patch patches[] = {
        {32U, 4U, UINT32_C(0xdeadbeef)}, {46U, 2U, UINT32_C(0xffff)},
        {48U, 2U, UINT32_C(0xffff)}, {50U, 2U, UINT32_C(0xffff)}
    };
    if (!elf_case_apply_patches(buffer, length, patches, 4U)) return 0U;
    for (size_t i = length; i < (size_t)ELF_CASE_SWEEP_FILE_BYTES; ++i)
        buffer[i] = (uint8_t)(UINT8_C(0xee) ^ (uint8_t)i);
    return (size_t)ELF_CASE_SWEEP_FILE_BYTES;
}

/* Every prefix ending before the last critical file byte refuses; prefixes that
 * cut only the ignored trailing region still load. */
#define ELF_CASE_TRUNCATION_REFUSAL_END (ELF_CASE_FILE_BYTES - 1U)       /* 151 */
#define ELF_CASE_TRUNCATION_VALID_START ELF_CASE_FILE_BYTES              /* 152 */
#define ELF_CASE_TRUNCATION_VALID_END (ELF_CASE_SWEEP_FILE_BYTES - 1U)   /* 199 */

#define ELF_CASE_HEADER_VALUES 3U
#define ELF_CASE_HEADER_SWEEP_ENTRIES (ELF_CASE_EHDR_BYTES * ELF_CASE_HEADER_VALUES)
#define ELF_CASE_PHDR_SWEEP_ENTRIES (ELF_CASE_PHDR_BYTES * ELF_CASE_HEADER_VALUES)

static const uint8_t elf_case_sweep_values[ELF_CASE_HEADER_VALUES] = {
    UINT8_C(0x00), UINT8_C(0x01), UINT8_C(0xff)
};

#endif
