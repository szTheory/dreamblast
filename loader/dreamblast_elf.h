#ifndef DREAMBLAST_ELF_H
#define DREAMBLAST_ELF_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DBELF_API_REVISION UINT32_C(1)
/* Experimental source API; no stable ABI. The loader is a pure transform over
 * borrowed bytes: it allocates nothing, performs no I/O and keeps no mutable
 * global state. The host owns the file read and the caller owns every buffer.
 * The API is not a process sandbox. */
typedef enum dbelf_status {
    DBELF_OK = 0, DBELF_INVALID_ARGUMENT, DBELF_REFUSED, DBELF_CAPACITY
} dbelf_status;
/* One stable refusal class per rejected input, never hand-pinned by callers.
 * The names below are part of the public refusal contract. */
typedef enum dbelf_reason {
    DBELF_NONE = 0, DBELF_TOO_SMALL, DBELF_TOO_LARGE, DBELF_BAD_MAGIC,
    DBELF_BAD_CLASS, DBELF_BAD_ENDIAN, DBELF_BAD_TYPE, DBELF_BAD_MACHINE,
    DBELF_BAD_VERSION, DBELF_BAD_EHSIZE, DBELF_BAD_PHENTSIZE, DBELF_BAD_PHNUM,
    DBELF_UNSUPPORTED_FLAGS, DBELF_BAD_PHDR_TABLE, DBELF_UNSUPPORTED_SEGMENT,
    DBELF_SEGMENT_FILE_BOUNDS, DBELF_FILESZ_GT_MEMSZ, DBELF_OUTSIDE_RAM,
    DBELF_RESERVED_REGION, DBELF_SEGMENT_OVERLAP, DBELF_SPAN_TOO_LARGE,
    DBELF_ODD_ADDRESS_OR_LENGTH, DBELF_ENTRY_OUTSIDE, DBELF_NO_LOAD_SEGMENT,
    DBELF_VADDR_PADDR_MISMATCH
} dbelf_reason;
/* The address window supplied by a profile: the guest RAM base and size, and
 * the largest flat image the caller accepts. The loader always refuses a
 * segment overlapping the hard-coded reserved region [ram_base,
 * ram_base + 0x4000) and refuses an input file longer than image_max plus a
 * 64 KiB allowance (DBELF_LENGTH_SLACK). image_max caps the flattened span
 * rounded up to an even length, so an accepted length never exceeds it. */
typedef struct dbelf_limits {
    uint32_t ram_base, ram_size, image_max;
} dbelf_limits;
/* load_address, entry, segments and length are valid only on DBELF_OK. flags is
 * the observed machine flags value and is also valid only on DBELF_OK. reason
 * and reason_file_offset are set on every call that received a readable info
 * pointer: reason names the refusal, or DBELF_NONE on success, and
 * reason_file_offset is the byte offset of the offending field or program-header
 * record, or the input length when the fault is "too short". */
typedef struct dbelf_image {
    uint32_t load_address, entry, segments;
    size_t length;
    uint32_t flags;
    dbelf_reason reason;
    uint32_t reason_file_offset;
} dbelf_image;
/* Valid, aligned native pointers are caller preconditions, and out, elf and
 * info must be disjoint spans: the loader zero-fills out before copying from
 * elf. Builds the plan first and writes out only after every check passes: a
 * refusal leaves out and info's success fields untouched. On success one
 * contiguous image spans the lowest segment start through the highest segment
 * end with gaps and BSS tails zero-filled; length is a byte count, rounded up
 * to an even number. */
dbelf_status dbelf_flatten(const uint8_t *elf, size_t elf_length,
                           const dbelf_limits *limits,
                           uint8_t *out, size_t out_capacity,
                           dbelf_image *info);
/* Lowercase snake_case text for every reason member; immutable library-lifetime
 * data. */
const char *dbelf_reason_name(dbelf_reason reason);
#ifdef __cplusplus
}
#endif
#endif
