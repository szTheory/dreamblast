#ifndef DBPROBE_REASONS_H
#define DBPROBE_REASONS_H
/* Probe reason registry, in the exact order of docs/probe-reasons.json. The names, in this order,
 * are the published contract. Codes are append-only: never renumber, rename or remove one. The probe
 * tool owns this enum; it is not part of the public core API. tests/test_probe_reasons.py compares
 * this order and count against the registry, so a divergence fails before any report is written. */
#define DBPROBE_REGISTRY_VERSION 1U
#define DBPROBE_REASON_COUNT 28

typedef enum dbprobe_reason {
    DBPROBE_OK = 0,
    DBPROBE_UNSUPPORTED_OPCODE,
    DBPROBE_UNSUPPORTED_FPU_OPCODE,
    DBPROBE_UNIMPLEMENTED_SYSTEM_INSTRUCTION,
    DBPROBE_UNIMPLEMENTED_REGISTER_READ,
    DBPROBE_UNIMPLEMENTED_REGISTER_WRITE,
    DBPROBE_LOAD_FAULT,
    DBPROBE_STORE_FAULT,
    DBPROBE_FETCH_FAULT,
    DBPROBE_ILLEGAL_SLOT,
    DBPROBE_MISSING_SYSCALL_VECTOR,
    DBPROBE_MISSING_SYSCALL_FUNCTION,
    DBPROBE_DMA_ERROR,
    DBPROBE_DISC_COMMAND_UNSUPPORTED,
    DBPROBE_DISC_READ_ERROR,
    DBPROBE_FLASH_ACCESS_REFUSED,
    DBPROBE_INTERRUPT_WAIT,
    DBPROBE_INFINITE_LOOP,
    DBPROBE_BUDGET,
    DBPROBE_TIMEOUT,
    DBPROBE_FRAME,
    DBPROBE_MARKER,
    DBPROBE_REFUSED,
    DBPROBE_HARNESS_FAILURE,
    DBPROBE_BL1_EXCEPTION,
    DBPROBE_SECURITY_MISMATCH,
    DBPROBE_UNIFORM_FRAME,
    DBPROBE_FRAME_RECORD_MISMATCH
} dbprobe_reason;

/* No translation unit includes this header in Plan 02, so these assertions compile from Plan 04 on,
 * when the probe driver includes probe_reasons.h in both the probe and default builds. */
_Static_assert((int)DBPROBE_HARNESS_FAILURE == 23, "harness_failure keeps code 23");
_Static_assert((int)DBPROBE_BL1_EXCEPTION == 24, "bl1_exception keeps code 24");
_Static_assert((int)DBPROBE_SECURITY_MISMATCH == 25, "security_mismatch keeps code 25");
_Static_assert((int)DBPROBE_UNIFORM_FRAME == 26, "uniform_frame is code 26");
_Static_assert((int)DBPROBE_FRAME_RECORD_MISMATCH == 27, "frame_record_mismatch is code 27");
_Static_assert((int)DBPROBE_FRAME_RECORD_MISMATCH + 1 == (int)DBPROBE_REASON_COUNT, "one enumerator per code");
#endif
