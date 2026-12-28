#ifndef DREAMBLAST_DREAMBLAST_H
#define DREAMBLAST_DREAMBLAST_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DB_PROFILE_ID "dreamcast-direct-load-diagnostic"
#define DB_SCENE_PROFILE_ID "dreamcast-direct-load-scene"
#define DB_VIDEO_PROFILE_ID "dreamcast-direct-load-video"
#define DB_PROGRAM_PROFILE_ID "dreamcast-direct-load-program"
#define DB_ELF_PROFILE_ID "dreamcast-direct-load-elf"
#define DB_DISC_PROFILE_ID "dreamcast-hle-disc-boot"
#define DB_BOOT_PROFILE_ID "dreamcast-bios-disc-boot"
#define DB_RAM_BASE UINT32_C(0x8c010000)
#define DB_RAM_SIZE UINT32_C(256)
#define DB_SCENE_RAM_BASE UINT32_C(0x8c000000)
#define DB_SCENE_RAM_SIZE UINT32_C(0x01000000)
#define DB_SCENE_VRAM_BASE UINT32_C(0xa5000000)
#define DB_SCENE_VRAM_SIZE UINT32_C(0x00800000)
#define DB_SCENE_IMAGE_MAX UINT32_C(65536)
#define DB_SCENE_ENTRY UINT32_C(0x8c010000)
#define DB_SCENE_STACK UINT32_C(0x8cfffffc)
#define DB_PROGRAM_ENTRY UINT32_C(0x8c010000)
#define DB_PROGRAM_STACK UINT32_C(0x8cfffffc)
#define DB_PROGRAM_IMAGE_MAX UINT32_C(65536)
#define DB_ELF_IMAGE_MAX UINT32_C(0x00020000)
#define DB_PROGRAM_EXIT UINT32_C(0xfffffff0)
#define DB_DISC_BOOT_ADDRESS UINT32_C(0x8c008000)
#define DB_DISC_BOOT_BYTES UINT32_C(32768)
#define DB_DISC_IMAGE_MAX UINT32_C(0x00400000)
#define DB_BIOS_BYTES UINT32_C(0x00200000)
#define DB_FLASH_BYTES UINT32_C(0x00020000)
#define DB_FLASH_BASE UINT32_C(0x00200000)
#define DB_BOOT_RESET_PC UINT32_C(0xa0000000)
#define DB_BOOT_SR_INITIAL UINT32_C(0x700000f0)
#define DB_SECTOR_USER_BYTES UINT32_C(2048)
#define DB_SECTOR_RAW_BYTES UINT32_C(2352)
#define DB_SERIAL_CAPACITY UINT32_C(4096)
#define DB_PVR_BASE UINT32_C(0xa05f8000)
#define DB_PVR_FB_CFG_1 (DB_PVR_BASE + UINT32_C(0x44))
#define DB_PVR_FB_CFG_2 (DB_PVR_BASE + UINT32_C(0x48))
#define DB_PVR_FB_ADDR (DB_PVR_BASE + UINT32_C(0x50))
#define DB_PVR_FB_SIZE (DB_PVR_BASE + UINT32_C(0x5c))
#define DB_FRAME_WIDTH UINT32_C(320)
#define DB_FRAME_HEIGHT UINT32_C(240)
#define DB_FRAME_STRIDE_BYTES UINT32_C(640)
#define DB_FRAME_BYTES UINT32_C(153600)
#define DB_FRAME_MAX_BYTES UINT32_C(614400)
#define DB_MAILBOX (DB_RAM_BASE + UINT32_C(0x14))
#define DB_MAX_BUDGET UINT32_C(1000000)
#define DB_API_REVISION UINT32_C(12)
#define DB_AUDIO_SAMPLE_RATE UINT32_C(44100)
#define DB_AUDIO_CHANNELS UINT32_C(2)
#define DB_AUDIO_MAX_FRAMES UINT32_C(4096)
#define DB_SCENE_BUTTON_A UINT16_C(0x0004)
#define DB_SCENE_BUTTON_B UINT16_C(0x0002)
#define DB_SCENE_BUTTON_X UINT16_C(0x0400)
#define DB_SCENE_BUTTON_Y UINT16_C(0x0200)
#define DB_SCENE_BUTTON_START UINT16_C(0x0008)
#define DB_SCENE_BUTTON_UP UINT16_C(0x0010)
#define DB_SCENE_BUTTON_DOWN UINT16_C(0x0020)
#define DB_SCENE_BUTTON_LEFT UINT16_C(0x0040)
#define DB_SCENE_BUTTON_RIGHT UINT16_C(0x0080)
#define DB_SCENE_BUTTON_MASK UINT16_C(0x06fe)
typedef struct db_machine db_machine;
typedef enum db_status {
    DB_OK = 0, DB_INVALID_ARGUMENT, DB_UNSUPPORTED, DB_RESOURCE_EXHAUSTED,
    DB_LIMIT_EXCEEDED, DB_NO_OUTPUT
} db_status;
typedef enum db_stop {
    DB_STOP_BUDGET = 0, DB_STOP_UNSUPPORTED_OPCODE, DB_STOP_FETCH_FAULT,
    DB_STOP_STORE_FAULT, DB_STOP_LOAD_FAULT, DB_STOP_ILLEGAL_SLOT,
    DB_STOP_MAPLE_FAULT, DB_STOP_AICA_FAULT, DB_STOP_PROGRAM_RETURN,
    DB_STOP_SERIAL_FULL,
    /* Execution reached a BIOS vector or function outside the supported set;
     * fault_address holds the sentinel and opcode the low sixteen bits of r7. */
    DB_STOP_BIOS_VECTOR,
    /* The boot profile accepted an exception while SR.BL was set; fault_address holds
     * the exception event code (0x160 for TRAPA, 0x800 or 0x820 for FPU-disable) and
     * pc holds the faulting instruction address. Nothing retires and nothing mutates. */
    DB_STOP_BL1_EXCEPTION
} db_stop;
typedef struct db_profile {
    const char *id;
    const char *work_unit;
    const char *unsupported;
    uint32_t ram_base, ram_size, entry, stack, mailbox, max_budget;
    uint32_t initial_gpr[16];
    uint32_t little_endian;
    uint32_t vram_base, vram_size, image_max, initial_t;
    uint32_t initial_sr, initial_vbr, initial_fpscr, initial_pr;
} db_profile;
typedef struct db_snapshot {
    uint32_t gpr[16];
    uint32_t pc;
    uint32_t loaded;
    uint64_t retired;
    uint32_t pending_branch, branch_target;
    uint32_t t;
} db_snapshot;
typedef struct db_run_result {
    db_stop stop;
    uint32_t requested, retired;
    uint64_t cumulative_retired;
    uint32_t pc, fault_address;
    uint16_t opcode;
} db_run_result;
typedef enum db_pixel_format {
    DB_PIXEL_FORMAT_RGB565_LE = 1,
    DB_PIXEL_FORMAT_RGB555_LE = 2
} db_pixel_format;
typedef struct db_framebuffer_snapshot {
    uint32_t width, height, stride_bytes, format, valid, length_bytes;
    uint32_t vram_offset;
    uint64_t source_revision, retired;
} db_framebuffer_snapshot;
typedef struct db_scene_input {
    uint16_t pressed_buttons;
    uint8_t right_trigger, left_trigger, stick_x, stick_y;
} db_scene_input;
typedef enum db_audio_format {
    DB_AUDIO_FORMAT_PCM16_LE = 1
} db_audio_format;
typedef struct db_audio_snapshot {
    uint32_t format, sample_rate, channels, frames, bytes;
    uint64_t start_sample, end_sample;
} db_audio_snapshot;
typedef struct db_serial_snapshot {
    uint32_t copied, pending, bit_rate_register;
    uint64_t start_offset, end_offset;
} db_serial_snapshot;
/* Read-only probe counters for the boot profile. syscalls is indexed by BIOS vector word in
 * this order: SYSINFO (0xB0), ROMFONT (0xB4), FLASHROM (0xB8), MISC/GD (0xBC), GDROM2 (0xC0)
 * and SYSTEM (0xE0), never by the r7 selector class. interrupts is indexed by Holly level:
 * IML6 at 0, IML4 at 1 and IML2 at 2. last_device_read and last_device_write hold the most
 * recent device access address, or 0 when none has occurred. */
typedef struct db_probe_counters {
    uint32_t syscalls[6];
    uint32_t g1_commands;
    uint32_t g1_reads;
    uint32_t pvr_writes;
    uint32_t ta_writes;
    uint32_t dma_starts;
    uint32_t dma_completions;
    uint32_t interrupts[3];
    uint32_t flash_reads;
    uint32_t flash_writes;
    uint32_t last_device_read;
    uint32_t last_device_write;
} db_probe_counters;
typedef enum db_sector_form {
    DB_SECTOR_USER_2048 = 0, DB_SECTOR_RAW_2352
} db_sector_form;
typedef enum db_sector_status {
    DB_SECTOR_OK = 0, DB_SECTOR_INVALID_ARGUMENT, DB_SECTOR_OUT_OF_RANGE,
    DB_SECTOR_NOT_DATA, DB_SECTOR_NO_RAW, DB_SECTOR_IO_ERROR
} db_sector_status;
/* Host-supplied sector read. The address is a logical block address, never the
 * address plus 150. Exactly DB_SECTOR_USER_BYTES (user form) or
 * DB_SECTOR_RAW_BYTES (raw form) bytes are written to out, and only when the
 * return value is DB_SECTOR_OK; capacity must be at least that size. Nothing is
 * synthesized: an unreadable, absent or non-data sector is an explicit status.
 * The Core calls the attached reader during a guest request and opens no file. */
typedef db_sector_status (*db_sector_read)(void *context, uint32_t lba,
                                           db_sector_form form, uint8_t *out,
                                           size_t capacity);
#define DB_DISC_MAX_TRACKS UINT32_C(99)
/* One track of the disc layout a host attaches. number is 1 to 99; start_lba and
 * sector_count place the track in logical block addresses; data is 1 for a data
 * track and 0 for an audio track. */
typedef struct db_disc_track {
    uint32_t number, start_lba, sector_count, data;
} db_disc_track;
/* The track table the Core cannot derive from a reader alone. Only the first
 * track_count entries are read. */
typedef struct db_disc_layout {
    uint32_t track_count;
    db_disc_track tracks[DB_DISC_MAX_TRACKS];
} db_disc_layout;
/* Experimental source API; no stable ABI. Host serializes calls per instance.
 * Valid, aligned native pointers and disjoint argument/output/instance spans are
 * caller preconditions. The API is not a process sandbox. */
/* Failure leaves metadata unchanged. Strings are immutable library-lifetime data. */
db_status db_get_profile(const char *profile_id, db_profile *out);
/* Immutable source/configuration identity, not archive digest or authentication. */
const char *db_build_identity(void);
/* Valid out is cleared on failure. Successful create transfers sole ownership. */
db_status db_create(const char *profile_id, db_machine **out);
/* NULL is allowed; aliases become invalid after destruction. */
void db_destroy(db_machine *machine);
/* Borrow bytes for this call; success copies them and resets the diagnostic
 * state. All refused loads preserve the active state. Entry must be in image.
 * The boot profile has no host image and refuses this call: its entry is the
 * attached firmware's reset vector. */
db_status db_load(db_machine *machine, const uint8_t *bytes, size_t length,
                  uint32_t load_address, uint32_t entry);
/* Restores last successful copied image/load/entry and initial diagnostic state.
 * No allocation. NULL/unloaded refusal leaves state unchanged. Not console reset.
 * The boot profile resets to its firmware reset vector; it has no loadable image. */
db_status db_reset(db_machine *machine);
/* Attaches a host sector reader and its track layout to a disc-profile machine.
 * Ownership: the host owns read and context for as long as they are attached; the
 * Core copies the layout and never frees, closes or retains anything else.
 * Statuses: a NULL machine is DB_INVALID_ARGUMENT and a machine of another
 * profile is DB_UNSUPPORTED. A NULL read detaches the reader, the context and the
 * layout. Otherwise the layout must be non-NULL with 1 to DB_DISC_MAX_TRACKS
 * tracks, numbers strictly increasing within 1 to 99, data 0 or 1, no overlap in
 * address order, and start_lba + sector_count + 150 not above 0xFFFFFF; a
 * failure is DB_INVALID_ARGUMENT. A failed call changes nothing. Every successful
 * call (attach, replace or detach) replaces reader, context and layout together,
 * discards any outstanding drive request and clears the drive ready state, and
 * leaves guest RAM and registers untouched.
 * Reentrancy: the reader must not call any function of this API on the machine
 * that is calling it. A nested call to this function is detected and refused with
 * DB_INVALID_ARGUMENT, changing nothing; the effect of any other nested call is
 * undefined and is the host's error. */
db_status db_set_sector_reader(db_machine *machine, db_sector_read read,
                               void *context, const db_disc_layout *layout);
/* Attaches a host BIOS and flash to a boot-profile machine. The Core copies both spans and
 * never receives a path or opens a file: bios must point to exactly DB_BIOS_BYTES bytes and
 * flash to exactly DB_FLASH_BYTES bytes; the caller validates file size before this call.
 * Ownership: the host owns both buffers for the duration of the call; the Core retains copies.
 * Statuses: a NULL machine, one NULL image or a nested call is DB_INVALID_ARGUMENT; a machine
 * of another profile is DB_UNSUPPORTED. Both NULL detaches the firmware. A failed call changes
 * nothing. A successful call replaces both spans together, resets the declared boot state
 * (PC DB_BOOT_RESET_PC) and marks the machine loaded; re-attaching after a guest run also
 * clears the probe counters. Firmware survives db_reset, as an attached reader does.
 * Reentrancy: this call must not be made from inside itself; a nested call is detected and
 * refused with DB_INVALID_ARGUMENT, changing nothing. */
db_status db_set_firmware(db_machine *machine, const uint8_t *bios, const uint8_t *flash);
/* Copies the boot profile's probe counters into caller storage. Refusal leaves out unchanged:
 * a NULL machine or NULL out is DB_INVALID_ARGUMENT and a machine of another profile is
 * DB_UNSUPPORTED. The copy performs no allocation, has no guest-visible effect and reads no
 * host clock; reset clears the counters. */
db_status db_get_probe_counters(const db_machine *machine, db_probe_counters *out);
/* Budget is retired instructions, not cycles. Zero does no work. Refusal leaves
 * state and out unchanged. Guest stops return DB_OK with an explicit reason.
 * A faulting instruction never retires or partially mutates state. A branch may
 * retire before its slot: pending target survives calls, zero budgets and faults.
 * A successful slot transfers to the captured target and clears pending state. */
db_status db_run(db_machine *machine, uint32_t budget, db_run_result *out);
/* Copies independent values. Refusal leaves caller output unchanged. */
db_status db_inspect(const db_machine *machine, db_snapshot *out);
db_status db_read_memory(const db_machine *machine, uint32_t address,
                         uint8_t *destination, size_t length);
/* Copies a selected framebuffer into caller storage. The scene profile copies
 * its one tuple; the video profile copies a named row. This is a bounded memory
 * observation, not a timed frame, VBlank, or display clock. */
db_status db_copy_framebuffer(const db_machine *machine, uint8_t *destination,
                              size_t capacity, db_framebuffer_snapshot *out);
/* Copies one logical port-A controller state into a loaded scene instance.
 * Unknown pressed-button bits are refused; no guest RAM or device time changes. */
db_status db_submit_input(db_machine *machine, const db_scene_input *input);
/* Advances independent PCM16 stereo sample frames from guest AICA state. Up to
 * DB_AUDIO_MAX_FRAMES per call; positive counts require non-NULL caller storage
 * for all output bytes (NULL is invalid, short capacity is resource exhaustion).
 * Zero frames permit NULL/zero output and return zero counts with unchanged
 * sample position without validating or advancing the voice. Any refusal
 * preserves destination, metadata and machine state. */
db_status db_advance_audio(db_machine *machine, uint32_t frames,
                           uint8_t *destination, size_t capacity,
                           db_audio_snapshot *out);
/* Drains captured serial transmit bytes. The program, ELF and disc boot profiles
 * share the program device map and support it; the BIOS boot profile maps its serial registers as accepted-and-recorded stub bytes and returns DB_UNSUPPORTED, as does every other profile. A NULL machine, NULL out, an
 * unloaded machine, or a NULL destination with a non-zero capacity is
 * DB_INVALID_ARGUMENT. The call copies and removes the oldest
 * min(capacity, pending) captured bytes; capacity 0 only queries. Offsets count
 * bytes captured since the last load or reset: start_offset is the offset of the
 * first byte copied by this call and end_offset is one past the newest captured
 * byte, so end_offset - start_offset equals copied plus the pending bytes left.
 * bit_rate_register is the last value stored to the bit rate register, 0 if
 * none. The buffer holds DB_SERIAL_CAPACITY bytes; a store that needs a full
 * buffer stops with DB_STOP_SERIAL_FULL without retiring, and draining then
 * resuming loses nothing. Reset and a successful load clear the buffer; a
 * refused load does not. Any refusal preserves destination, out and machine
 * state. DB_PROGRAM_EXIT, the boot values and instant transmit are project
 * declarations, and the buffer is transmit capture, not serial-port emulation. */
db_status db_drain_serial(db_machine *machine, uint8_t *destination,
                          size_t capacity, db_serial_snapshot *out);
#ifdef __cplusplus
}
#endif
#endif
