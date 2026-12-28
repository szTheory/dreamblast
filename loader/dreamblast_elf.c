#include "dreamblast_elf.h"

#include <string.h>

#define DBELF_EHDR_SIZE 52U
#define DBELF_PHDR_SIZE 32U
#define DBELF_PH_MAX 16U
/* Spare slots beyond the enforced header count so a bound-off-by-one mutant
 * still writes inside the plan and is caught by a missing refusal, never a
 * crash. */
#define DBELF_SEG_SLOTS 24U
#define DBELF_RESERVED_SIZE UINT32_C(0x4000)
#define DBELF_LENGTH_SLACK UINT64_C(0x10000)

#define DBELF_E_TYPE_OFFSET 16U
#define DBELF_E_MACHINE_OFFSET 18U
#define DBELF_E_ENTRY_OFFSET 24U
#define DBELF_E_PHOFF_OFFSET 28U
#define DBELF_E_FLAGS_OFFSET 36U
#define DBELF_E_EHSIZE_OFFSET 40U
#define DBELF_E_PHENTSIZE_OFFSET 42U
#define DBELF_E_PHNUM_OFFSET 44U

#define DBELF_PT_LOAD 1U
#define DBELF_PT_DYNAMIC 2U
#define DBELF_PT_INTERP 3U
#define DBELF_PT_TLS 7U
#define DBELF_PF_X 1U
#define DBELF_EM_SH 42U
#define DBELF_ET_EXEC 2U

typedef struct dbelf_seg {
    uint32_t vaddr, offset, filesz, memsz, flags, record;
} dbelf_seg;

typedef struct dbelf_plan {
    uint32_t segments;
    dbelf_seg seg[DBELF_SEG_SLOTS];
} dbelf_plan;

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t capped_length(size_t length) {
    return length > (size_t)UINT32_MAX ? UINT32_MAX : (uint32_t)length;
}

static dbelf_status refuse(dbelf_image *info, dbelf_reason reason, uint32_t offset) {
    info->reason = reason;
    info->reason_file_offset = offset;
    return DBELF_REFUSED;
}

static int machine_class_accepted(uint32_t flags) {
    if ((flags & (UINT32_C(0x100) | UINT32_C(0x8000))) != 0U) return 0;
    const uint32_t machine_class = flags & UINT32_C(0x1f);
    return machine_class == UINT32_C(9) || machine_class == UINT32_C(0xc) ||
           machine_class == UINT32_C(0x10) || machine_class == UINT32_C(0x11) ||
           machine_class == UINT32_C(0x12);
}

static int align_accepted(uint32_t align) {
    return align == 0U || align == 1U || (align & (align - 1U)) == 0U;
}

dbelf_status dbelf_flatten(const uint8_t *elf, size_t elf_length,
                           const dbelf_limits *limits,
                           uint8_t *out, size_t out_capacity,
                           dbelf_image *info) {
    if (info != NULL) {
        info->reason = DBELF_NONE;
        info->reason_file_offset = 0U;
    }
    if (elf == NULL || limits == NULL || info == NULL || out == NULL || elf_length == 0U)
        return DBELF_INVALID_ARGUMENT;

    if (elf_length < (size_t)DBELF_EHDR_SIZE)
        return refuse(info, DBELF_TOO_SMALL, capped_length(elf_length));

    if (elf_length > (size_t)limits->image_max &&
        (uint64_t)elf_length - (uint64_t)limits->image_max > DBELF_LENGTH_SLACK)
        return refuse(info, DBELF_TOO_LARGE, capped_length(elf_length));

    /* A file longer than the 32-bit reason field can address is refused before
     * any offset arithmetic, so the record offset and reason stay representable. */
    if (elf_length > (size_t)UINT32_MAX)
        return refuse(info, DBELF_TOO_LARGE, capped_length(elf_length));

    if (elf[0] != UINT8_C(0x7f) || elf[1] != (uint8_t)'E' ||
        elf[2] != (uint8_t)'L' || elf[3] != (uint8_t)'F')
        return refuse(info, DBELF_BAD_MAGIC, 0U);
    if (elf[4] != UINT8_C(1)) return refuse(info, DBELF_BAD_CLASS, 4U);
    if (elf[5] != UINT8_C(1)) return refuse(info, DBELF_BAD_ENDIAN, 5U);
    if (elf[6] != UINT8_C(1)) return refuse(info, DBELF_BAD_VERSION, 6U);
    if (le16(elf + DBELF_E_TYPE_OFFSET) != DBELF_ET_EXEC)
        return refuse(info, DBELF_BAD_TYPE, DBELF_E_TYPE_OFFSET);
    if (le16(elf + DBELF_E_MACHINE_OFFSET) != DBELF_EM_SH)
        return refuse(info, DBELF_BAD_MACHINE, DBELF_E_MACHINE_OFFSET);
    if (le16(elf + DBELF_E_EHSIZE_OFFSET) != DBELF_EHDR_SIZE)
        return refuse(info, DBELF_BAD_EHSIZE, DBELF_E_EHSIZE_OFFSET);
    if (le16(elf + DBELF_E_PHENTSIZE_OFFSET) != DBELF_PHDR_SIZE)
        return refuse(info, DBELF_BAD_PHENTSIZE, DBELF_E_PHENTSIZE_OFFSET);

    const uint32_t phnum = le16(elf + DBELF_E_PHNUM_OFFSET);
    if (phnum == 0U || phnum > DBELF_PH_MAX)
        return refuse(info, DBELF_BAD_PHNUM, DBELF_E_PHNUM_OFFSET);

    const uint32_t phoff = le32(elf + DBELF_E_PHOFF_OFFSET);
    const uint64_t table_bytes = (uint64_t)phnum * (uint64_t)DBELF_PHDR_SIZE;
    if ((uint64_t)phoff > (uint64_t)elf_length ||
        table_bytes > (uint64_t)elf_length - (uint64_t)phoff)
        return refuse(info, DBELF_BAD_PHDR_TABLE, DBELF_E_PHOFF_OFFSET);

    const uint32_t flags = le32(elf + DBELF_E_FLAGS_OFFSET);
    if (!machine_class_accepted(flags))
        return refuse(info, DBELF_UNSUPPORTED_FLAGS, DBELF_E_FLAGS_OFFSET);

    dbelf_plan plan;
    plan.segments = 0U;
    for (uint32_t i = 0U; i < phnum; ++i) {
        /* The record offset is computed in 64 bits so it cannot wrap; the
         * length cap above proves it is representable in the reason field. */
        const uint64_t record_wide =
            (uint64_t)phoff + (uint64_t)i * (uint64_t)DBELF_PHDR_SIZE;
        const uint32_t record = (uint32_t)record_wide;
        const size_t at = (size_t)record_wide;
        const uint32_t type = le32(elf + at);
        if (type == DBELF_PT_DYNAMIC || type == DBELF_PT_INTERP || type == DBELF_PT_TLS)
            return refuse(info, DBELF_UNSUPPORTED_SEGMENT, record);
        if (type != DBELF_PT_LOAD) continue;

        const uint32_t offset = le32(elf + at + 4U);
        const uint32_t vaddr = le32(elf + at + 8U);
        const uint32_t paddr = le32(elf + at + 12U);
        const uint32_t filesz = le32(elf + at + 16U);
        const uint32_t memsz = le32(elf + at + 20U);
        const uint32_t seg_flags = le32(elf + at + 24U);
        const uint32_t align = le32(elf + at + 28U);

        if ((uint64_t)filesz > (uint64_t)memsz)
            return refuse(info, DBELF_FILESZ_GT_MEMSZ, record);
        if ((uint64_t)offset > (uint64_t)elf_length ||
            (uint64_t)filesz > (uint64_t)elf_length - (uint64_t)offset)
            return refuse(info, DBELF_SEGMENT_FILE_BOUNDS, record);
        if ((vaddr & 1U) != 0U)
            return refuse(info, DBELF_ODD_ADDRESS_OR_LENGTH, record);
        if (vaddr != paddr)
            return refuse(info, DBELF_VADDR_PADDR_MISMATCH, record);
        if (!align_accepted(align))
            return refuse(info, DBELF_UNSUPPORTED_SEGMENT, record);
        if (memsz == 0U) continue;

        if (vaddr < limits->ram_base)
            return refuse(info, DBELF_OUTSIDE_RAM, record);
        const uint64_t relative = (uint64_t)vaddr - (uint64_t)limits->ram_base;
        if (relative > (uint64_t)limits->ram_size ||
            (uint64_t)memsz > (uint64_t)limits->ram_size - relative)
            return refuse(info, DBELF_OUTSIDE_RAM, record);

        const uint64_t reserved_end = (uint64_t)limits->ram_base + DBELF_RESERVED_SIZE;
        if ((uint64_t)vaddr < reserved_end &&
            (uint64_t)vaddr + (uint64_t)memsz > (uint64_t)limits->ram_base)
            return refuse(info, DBELF_RESERVED_REGION, record);

        if (plan.segments >= DBELF_SEG_SLOTS)
            return refuse(info, DBELF_UNSUPPORTED_SEGMENT, record);
        dbelf_seg *slot = &plan.seg[plan.segments];
        slot->vaddr = vaddr;
        slot->offset = offset;
        slot->filesz = filesz;
        slot->memsz = memsz;
        slot->flags = seg_flags;
        slot->record = record;
        ++plan.segments;
    }

    if (plan.segments == 0U)
        return refuse(info, DBELF_NO_LOAD_SEGMENT, DBELF_E_PHNUM_OFFSET);

    for (uint32_t i = 0U; i < plan.segments; ++i) {
        const uint64_t a_start = (uint64_t)plan.seg[i].vaddr;
        const uint64_t a_end = a_start + (uint64_t)plan.seg[i].memsz;
        for (uint32_t j = i + 1U; j < plan.segments; ++j) {
            const uint64_t b_start = (uint64_t)plan.seg[j].vaddr;
            const uint64_t b_end = b_start + (uint64_t)plan.seg[j].memsz;
            if (a_start < b_end && b_start < a_end)
                return refuse(info, DBELF_SEGMENT_OVERLAP, plan.seg[j].record);
        }
    }

    const uint32_t entry = le32(elf + DBELF_E_ENTRY_OFFSET);
    if ((entry & 1U) != 0U)
        return refuse(info, DBELF_ODD_ADDRESS_OR_LENGTH, DBELF_E_ENTRY_OFFSET);
    int entry_covered = 0;
    for (uint32_t i = 0U; i < plan.segments && entry_covered == 0; ++i) {
        const dbelf_seg *seg = &plan.seg[i];
        if ((seg->flags & DBELF_PF_X) != 0U && seg->filesz != 0U &&
            entry >= seg->vaddr &&
            (uint64_t)entry < (uint64_t)seg->vaddr + (uint64_t)seg->filesz)
            entry_covered = 1;
    }
    if (entry_covered == 0)
        return refuse(info, DBELF_ENTRY_OUTSIDE, DBELF_E_ENTRY_OFFSET);

    uint64_t min_start = plan.seg[0].vaddr;
    uint64_t max_end = (uint64_t)plan.seg[0].vaddr + (uint64_t)plan.seg[0].memsz;
    for (uint32_t i = 1U; i < plan.segments; ++i) {
        const uint64_t start = (uint64_t)plan.seg[i].vaddr;
        const uint64_t end = start + (uint64_t)plan.seg[i].memsz;
        if (start < min_start) min_start = start;
        if (end > max_end) max_end = end;
    }
    const uint64_t span = max_end - min_start;
    /* Round up to an even length before the cap check, so the accepted length
     * never exceeds image_max even when the caller supplies an odd cap. */
    const uint64_t rounded = (span + 1U) & ~(uint64_t)1U;
    if (rounded > (uint64_t)limits->image_max) {
        info->reason = DBELF_SPAN_TOO_LARGE;
        info->reason_file_offset = 0U;
        return DBELF_REFUSED;
    }
    const size_t length = (size_t)rounded;
    if (out_capacity < length) {
        info->reason = DBELF_SPAN_TOO_LARGE;
        info->reason_file_offset = 0U;
        return DBELF_CAPACITY;
    }

    memset(out, 0, length);
    for (uint32_t i = 0U; i < plan.segments; ++i) {
        const dbelf_seg *seg = &plan.seg[i];
        const size_t destination = (size_t)((uint64_t)seg->vaddr - min_start);
        memcpy(out + destination, elf + seg->offset, seg->filesz);
    }

    info->load_address = (uint32_t)min_start;
    info->entry = entry;
    info->segments = plan.segments;
    info->length = length;
    info->flags = flags;
    info->reason = DBELF_NONE;
    info->reason_file_offset = 0U;
    return DBELF_OK;
}

static const char *const reason_names[] = {
    "none", "too_small", "too_large", "bad_magic", "bad_class", "bad_endian",
    "bad_type", "bad_machine", "bad_version", "bad_ehsize", "bad_phentsize",
    "bad_phnum", "unsupported_flags", "bad_phdr_table", "unsupported_segment",
    "segment_file_bounds", "filesz_gt_memsz", "outside_ram", "reserved_region",
    "segment_overlap", "span_too_large", "odd_address_or_length",
    "entry_outside", "no_load_segment", "vaddr_paddr_mismatch"
};

const char *dbelf_reason_name(dbelf_reason reason) {
    const unsigned index = (unsigned)reason;
    if (index >= (unsigned)(sizeof(reason_names) / sizeof(reason_names[0])))
        return "unknown";
    return reason_names[index];
}
