/* Headless disc boot: opens a GDI (or a plain ISO or raw image at an explicit base LBA), boots it under the disc profile, runs the guest once and
 * prints exactly one JSON line. Exit codes follow db-outside-run: 0 returned, 3 refused,
 * 4 guest stop (including budget exhaustion), 5 harness failure. The input path is never
 * printed and guest bytes are printed only as hex. */
#include "dreamblast_disc.h"
#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
#include "probe_frame.h"
#endif
#include "probe_reasons.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Every stop by name; the assertion ties the table to the enum so a new stop cannot be left unnamed. */
static const char *const STOP_NAMES[] = {"budget", "unsupported_opcode", "fetch_fault", "store_fault", "load_fault",
                                         "illegal_slot", "maple_fault", "aica_fault", "program_return", "serial_full",
                                         "bios_vector", "bl1_exception"};
_Static_assert(sizeof(STOP_NAMES) / sizeof(STOP_NAMES[0]) == (size_t)DB_STOP_BL1_EXCEPTION + 1U,
               "one name per stop value");

/* The logging reader: forwards to the disc reader, keeps the first 64 requests (lba, form, status)
 * for evidence, and records the three facts the stage ladder needs for every request so a success
 * after the first 64 is not invisible. `ipbin` is the 45000-45015 IP-area range; `bootstrap` is the
 * distinct FAD 0xB065 (LBA 45007) read the BIOS issues after the license compare. */
#define READ_LOG_MAX 64U
typedef struct read_log {
    dbdisc_image *image;
    uint32_t count;
    uint32_t success; /* at least one DB_SECTOR_OK request */
    uint32_t ipbin; /* at least one successful request in the IP.BIN LBA range */
    uint32_t bootstrap; /* at least one successful request at LBA 45007 */
    uint64_t media_hash; /* FNV-1a-64 over every returned sector's bytes, in read order */
    struct { uint32_t lba, form, status; } entry[READ_LOG_MAX];
} read_log;

/* The FNV-1a-64 used for the media hash and the frame identity; no host library. */
static uint64_t logging_hash(uint64_t hash, const uint8_t *data, size_t length) {
    for (size_t i = 0U; i < length; ++i) {
        hash ^= (uint64_t)data[i];
        hash *= UINT64_C(0x100000001b3);
    }
    return hash;
}

static db_sector_status logging_read(void *context, uint32_t lba, db_sector_form form, uint8_t *out, size_t capacity) {
    read_log *log = context;
    const db_sector_status status = dbdisc_read_sector(log->image, lba, form, out, capacity);
    if (log->count < READ_LOG_MAX) {
        log->entry[log->count].lba = lba;
        log->entry[log->count].form = (uint32_t)form;
        log->entry[log->count].status = (uint32_t)status;
    }
    if (status == DB_SECTOR_OK) {
        const size_t size = form == DB_SECTOR_USER_2048 ? DB_SECTOR_USER_BYTES : DB_SECTOR_RAW_BYTES;
        log->media_hash = logging_hash(log->media_hash, out, size);
        log->success = 1U;
        if (lba >= UINT32_C(45000) && lba <= UINT32_C(45015)) log->ipbin = 1U;
        if (lba == UINT32_C(45007)) log->bootstrap = 1U;
    }
    ++log->count;
    return status;
}

#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
/* The fixed eight-stage milestone ladder, in registry order. The probe observes predicates; the
 * names are the published ladder and must match docs/probe-reasons.json exactly. */
#define PROBE_STAGE_COUNT 8
static const char *const PROBE_STAGES[PROBE_STAGE_COUNT] = {
    "firmware-mapped", "BIOS-entry", "disc-read", "IP.BIN", "1ST_READ", "PVR-init",
    "license-screen", "game-frame"};

typedef struct probe_stage_budget {
    int index;
    uint32_t value;
} probe_stage_budget;

typedef struct probe_options {
    const char *bios;
    const char *flash;
    const char *flash_source; /* "owner" or "generated", declared by --flash-source and never inferred */
    uint32_t budget; /* per-chunk retired budget, at most DB_MAX_BUDGET */
    uint32_t repeat;
    probe_stage_budget stage_budget[PROBE_STAGE_COUNT];
    unsigned stage_budget_count;
    int trace_set; /* a PC selector (--trace-pc or --trace-range) and at least one attachment */
    int trace_range_set; /* --trace-range LO HI matches any PC in [LO, HI]; otherwise one PC */
    uint32_t trace_pc, trace_word, trace_lo, trace_hi;
    int trace_word_set; /* --trace-word: read and record the word at trace_word */
    int trace_last; /* --trace-last keeps the last hit instead of stopping at the first */
    int trace_events;
    int g1_set; /* --trace-g1: observe the G1 packet and presented status at the traced PC */
    int watch_set; /* --watch-word records the first value and every change at a boundary */
    uint32_t watch_word;
} probe_options;

/* Probe-only observation of the saved PR. The public header is at its Core stop, so the probe
 * declares this one accessor itself; the boot unit owns the register. */
extern uint32_t db_boot_probe_pr(const db_machine *machine);

/* Probe-only observation of the G1 drive's received packet and presented status. The GD unit owns
 * the state; db_read_memory has no DB_MEMORY_G1 branch, so the task file is read only through these. */
extern uint32_t db_gd_probe_packet_size(const db_machine *machine);
extern uint32_t db_gd_probe_packet_word(const db_machine *machine, unsigned index);
extern uint32_t db_gd_probe_phase(const db_machine *machine);
extern uint32_t db_gd_probe_status(const db_machine *machine);

/* The index of one ladder stage, or -1 when the name is not a ladder spelling. */
static int probe_stage_index(const char *name) {
    for (int i = 0; i < PROBE_STAGE_COUNT; ++i)
        if (strcmp(name, PROBE_STAGES[i]) == 0) return i;
    return -1;
}

/* Reads at most bytes + 1 into out, whose capacity is bytes + 1. Returns 0 for exactly bytes,
 * 1 for a wrong size and -1 for an unreadable file. The extra byte is the oversize sentinel and
 * never reaches the core. The path is never printed. */
static int read_exact(const char *path, uint8_t *out, size_t bytes) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return -1;
    const size_t got = fread(out, 1U, bytes + 1U, file);
    const int failed = ferror(file);
    (void)fclose(file);
    if (failed != 0) return -1;
    return got == bytes ? 0 : 1;
}

/* Schema 2 opens every probe observation; the ladder stage is null when no stage was reached. */
static void probe_head(const char *status, const char *stage) {
    printf("{\"schema\":2,\"status\":\"%s\",\"stage\":", status);
    if (stage == NULL) fputs("null", stdout);
    else printf("\"%s\"", stage);
    printf(",\"profile\":\"%s\",\"api_revision\":%" PRIu32 ",\"build_identity\":\"%s\",\"registry_version\":%" PRIu32,
           DB_BOOT_PROFILE_ID, DB_API_REVISION, db_build_identity(), DBPROBE_REGISTRY_VERSION);
}

/* A pre-run refusal names one token. No stage was reached, so stage and index are empty. */
static int probe_refused_token(const char *token) {
    probe_head("refused", NULL);
    printf(",\"stage_index\":-1,\"stage_history\":[],\"reason\":\"%s\",\"detail\":{\"sub_reason\":\"%s\"}}\n",
           token, token);
    return 3;
}

static int probe_harness(const char *stage_name, const char *token) {
    const int index = stage_name != NULL ? probe_stage_index(stage_name) : -1;
    probe_head("harness-failure", stage_name);
    printf(",\"stage_index\":%d,\"stage_history\":[],\"detail\":{", index);
    if (stage_name != NULL) printf("\"stage\":\"%s\",", stage_name);
    printf("\"core_stop\":\"%s\"}}\n", token);
    return 5;
}

typedef struct probe_stage_state {
    int reached[PROBE_STAGE_COUNT];
    uint64_t retired[PROBE_STAGE_COUNT];
} probe_stage_state;

/* Records the first retired count at which one predicate became true. */
static void probe_stage_reach(probe_stage_state *state, int index, uint64_t retired) {
    if (index >= 0 && index < PROBE_STAGE_COUNT && state->reached[index] == 0) {
        state->reached[index] = 1;
        state->retired[index] = retired;
    }
}

static int probe_furthest(const probe_stage_state *state) {
    int furthest = -1;
    for (int i = 0; i < PROBE_STAGE_COUNT; ++i)
        if (state->reached[i] != 0) furthest = i;
    return furthest;
}

/* The two declared handoff addresses, the IP.BIN magic and the reader-log flags. A stage reached is
 * never a boot: the flags only say what was observed. */
typedef struct probe_handoff {
    int ipbin_pc_found;
    uint32_t ipbin_pc;
    int first_read_pc_found;
    uint32_t first_read_pc;
    int ipbin_magic;
    int ipbin_read;
    int bootstrap_read;
} probe_handoff;

/* The frame object the probe emits when it captured a raw non-uniform-or-uniform frame. */
typedef struct probe_frame {
    int captured;
    probe_frame_geometry geometry;
    int non_uniform;
    uint32_t uniform_value;
    uint64_t native_hash;
    uint64_t bios_identity;
    uint64_t media_hash;
    uint32_t fb_r_ctrl, fb_r_cfg2, fb_r_sof1, fb_r_sof2, fb_w_sof1, fb_r_size;
    uint32_t spg_control, spg_load;
} probe_frame;

/* The one-shot trace the owner lane asks for: the register file at the traced PC, the saved PR and
 * one watched word. It prints registers and one word, never a path and never a disc or BIOS byte. */
typedef struct probe_trace {
    int hit;
    uint32_t pc;
    uint64_t retired;
    uint32_t gpr[16];
    uint32_t pr;
    int word_requested;
    int word_read;
    unsigned word_reads;
    uint32_t word_address, word;
    int g1_set;
    uint32_t g1_packet_size, g1_packet[12], g1_phase, g1_status;
} probe_trace;

/* The watched word's first value, its first change and its last changes at chunk boundaries, so a
 * store can be named. The last changes matter: an unset mark is written once early and then stale. */
#define PROBE_WATCH_MAX 8U
typedef struct probe_watch {
    int active;
    uint32_t address, initial, final;
    unsigned changes;
    int first_recorded;
    struct { uint64_t retired; uint32_t pc, value; } first;
    struct { uint64_t retired; uint32_t pc, value; } entry[PROBE_WATCH_MAX]; /* ring of the last */
    unsigned next;
} probe_watch;

static uint32_t probe_le32(const uint8_t bytes[4]) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) |
        ((uint32_t)bytes[3] << 24U);
}

/* Samples a PC against the two declared handoff ranges. The P1/P2 aliases normalize through the
 * physical mask, so 0xAC008300 and 0x8C008300 both record. */
static void probe_handoff_observe(probe_handoff *handoff, uint32_t pc) {
    const uint32_t physical = pc & UINT32_C(0x1fffffff);
    if (handoff->ipbin_pc_found == 0 && physical >= UINT32_C(0x0c008300) &&
        physical <= UINT32_C(0x0c00b6ff)) {
        handoff->ipbin_pc_found = 1;
        handoff->ipbin_pc = pc;
    }
    if (handoff->first_read_pc_found == 0 && physical >= UINT32_C(0x0c010000)) {
        handoff->first_read_pc_found = 1;
        handoff->first_read_pc = pc;
    }
}

/* Reads the IP.BIN magic and the reader-log flags after a run. */
static void probe_handoff_finalize(db_machine *machine, const read_log *log, probe_handoff *handoff) {
    uint8_t magic[16];
    handoff->ipbin_read = log->ipbin != 0U;
    handoff->bootstrap_read = log->bootstrap != 0U;
    handoff->ipbin_magic = db_read_memory(machine, UINT32_C(0x8c008000), magic, sizeof magic) == DB_OK &&
        memcmp(magic, "SEGA SEGAKATANA ", sizeof magic) == 0;
}

/* Reads the display registers and the raw VRAM span through db_read_memory, decodes the scan-out and
 * hashes the exact bytes. A refused span leaves captured 0; nothing outside VRAM is ever read. */
static void probe_capture_frame(db_machine *machine, probe_frame *frame) {
    static uint8_t buffer[DB_SCENE_VRAM_SIZE];
    uint8_t word[4];
    uint32_t control = 0U, sof1 = 0U, sof2 = 0U, wsof1 = 0U, size = 0U, spg_control = 0U, spg_load = 0U;
    memset(frame, 0, sizeof *frame);
    if (db_read_memory(machine, UINT32_C(0xa05f8044), word, 4U) != DB_OK) return;
    control = probe_le32(word);
    /* A machine that never enabled the display (FB_R_CTRL bit 0) has no frame to capture. */
    if ((control & 1U) == 0U) return;
    if (db_read_memory(machine, UINT32_C(0xa05f8050), word, 4U) != DB_OK) return;
    sof1 = probe_le32(word);
    if (db_read_memory(machine, UINT32_C(0xa05f8054), word, 4U) != DB_OK) return;
    sof2 = probe_le32(word);
    if (db_read_memory(machine, UINT32_C(0xa05f8060), word, 4U) != DB_OK) return;
    wsof1 = probe_le32(word);
    if (db_read_memory(machine, UINT32_C(0xa05f805c), word, 4U) != DB_OK) return;
    size = probe_le32(word);
    if (db_read_memory(machine, UINT32_C(0xa05f80d4), word, 4U) != DB_OK) return;
    spg_control = probe_le32(word);
    if (db_read_memory(machine, UINT32_C(0xa05f80d8), word, 4U) != DB_OK) return;
    spg_load = probe_le32(word);
    const char *refusal = NULL;
    probe_frame_geometry geometry;
    if (probe_frame_decode(control, sof1, sof2, size, DB_SCENE_VRAM_SIZE, &geometry, &refusal) == 0)
        return;
    uint32_t at = 0U;
    while (at < geometry.bytes) {
        uint32_t take = geometry.bytes - at;
        if (take > UINT32_C(65536)) take = UINT32_C(65536);
        if (db_read_memory(machine, DB_SCENE_VRAM_BASE + geometry.address + at, buffer + at, take) != DB_OK)
            return;
        at += take;
    }
    int non_uniform = 0;
    uint32_t uniform_value = 0U;
    uint64_t hash = 0U;
    if (probe_frame_scan(buffer, geometry.bytes, geometry.bpp / 8U, &non_uniform, &uniform_value, &hash,
                         &refusal) == 0)
        return;
    frame->captured = 1;
    frame->geometry = geometry;
    frame->non_uniform = non_uniform;
    frame->uniform_value = uniform_value;
    frame->native_hash = hash;
    frame->fb_r_ctrl = control;
    /* FB_R_CFG2 is recorded, not latched, by the boot window, so this is the register's read-back
     * (zero until the window latches it) rather than a hardcoded observation. */
    if (db_read_memory(machine, UINT32_C(0xa05f8048), word, 4U) == DB_OK)
        frame->fb_r_cfg2 = probe_le32(word);
    frame->fb_r_sof1 = sof1;
    frame->fb_r_sof2 = sof2;
    frame->fb_w_sof1 = wsof1;
    frame->fb_r_size = size;
    frame->spg_control = spg_control;
    frame->spg_load = spg_load;
}

/* S0: the mapped BIOS reads through all three aliases and the flash reads at 0x00200000. */
static int probe_firmware_mapped(db_machine *machine) {
    static const uint32_t addresses[4] = {
        UINT32_C(0x00000000), UINT32_C(0x80000000), UINT32_C(0xa0000000), UINT32_C(0x00200000)};
    uint8_t byte = 0U;
    for (unsigned i = 0U; i < 4U; ++i)
        if (db_read_memory(machine, addresses[i], &byte, 1U) != DB_OK) return 0;
    return 1;
}

/* The BIOS vector words dispatch through 0xFFFFFF00 | V; only the GD vector (0xBC) has a function
 * table, and only a call with r6 == 0 reaches it. Project-authored agreement, not hardware. */
#define PROBE_BIOS_SENTINEL UINT32_C(0xffffff00)
#define PROBE_GD_VECTOR UINT32_C(0xbc)

/* The modelled device region of an address, or NULL when it is not one the classifier names. */
static const char *probe_region(uint32_t address) {
    const uint32_t physical = address & UINT32_C(0x1fffffff);
    if (physical >= DB_FLASH_BASE && physical < DB_FLASH_BASE + DB_FLASH_BYTES) return "flash";
    if (address >= UINT32_C(0xa05f7000) && address < UINT32_C(0xa05f7100)) return "g1";
    if (address >= DB_PVR_BASE && address < DB_PVR_BASE + UINT32_C(0x1000)) return "pvr";
    if (address >= UINT32_C(0xa05f6c00) && address <= UINT32_C(0xa05f6c1f)) return "maple";
    if (address >= UINT32_C(0xa0700000) && address <= UINT32_C(0xa0702800)) return "aica";
    return NULL;
}

/* S2/S3 from the G1 counters and the per-process read log, S4 from a completed GD-DMA transfer whose
 * destination is at or above 0x8C010000, and S5 from the PVR write counter; S6 is recorded after the
 * run when the frame is non-uniform. A read log is per process, so parallel images never share stage
 * state. Stage 2 (disc-read) is the first completed GD-DMA transfer, cross-checked with a successful
 * reader call: a plain read alone is not a transfer. Stage 3 (IP.BIN) requires the successful
 * IP-area read in 45000-45015 (`log->ipbin`) plus the bootstrap read at LBA 45007 or a second DMA
 * completion; a DMA pair alone cannot satisfy it. Stage 4 (1ST_READ) requires the same successful
 * reader evidence (a reader call and the IP-area read that must precede the boot file) plus a
 * completed DMA whose destination is in the 1ST_READ range, so an unrelated DMA cannot satisfy it.
 * The predicates are corroborated proxies, not a proof of which read fed which DMA: the DMA
 * registers carry no source LBA. The exact IP-area read length (seven sectors versus one 16-sector
 * read) is unresolved and the predicate does not depend on it. A stage reached is never a boot: only
 * status returned is a success. */
static void probe_update_stages(db_machine *machine, const read_log *log, probe_stage_state *state,
                                uint64_t retired, uint32_t pc) {
    db_probe_counters counters;
    if (db_get_probe_counters(machine, &counters) != DB_OK) return;
    if (counters.dma_completions >= 1U && log->success != 0U) probe_stage_reach(state, 2, retired);
    if (log->success != 0U && log->ipbin != 0U &&
        (log->bootstrap != 0U || counters.dma_completions >= 2U))
        probe_stage_reach(state, 3, retired);
    if (counters.pvr_writes != 0U) probe_stage_reach(state, 5, retired);
    if (counters.dma_completions >= 1U && log->success != 0U && log->ipbin != 0U) {
        uint8_t bytes[4];
        uint32_t star = 0U, completed = 0U;
        if (db_read_memory(machine, UINT32_C(0xa05f7404), bytes, 4U) == DB_OK) star = probe_le32(bytes);
        if (db_read_memory(machine, UINT32_C(0xa05f74f8), bytes, 4U) == DB_OK) completed = probe_le32(bytes);
        const uint32_t physical_pc = pc & UINT32_C(0x1fffffff);
        /* SB_GDLEND is the actual padded transfer length the core stored, so it is the span. The
         * programmed SB_GDLEN is not: a programmed zero means the whole transfer there. */
        if (completed != 0U && star >= UINT32_C(0x0c010000) && physical_pc >= star &&
            (uint64_t)physical_pc < (uint64_t)star + (uint64_t)completed)
            probe_stage_reach(state, 4, retired);
    }
}

/* The same byte-wise 16-bit sum with the sticky 0x1104 fold the generator and the G1 unit use, so
 * the report can say what the driver measured against the stored trailer. It reads only the bytes
 * the driver already holds; no owner firmware enters this file. */
static uint32_t probe_g1_checksum(const uint8_t *data, size_t length) {
    uint32_t accumulator = 0U, fold = 0U;
    for (size_t i = 0U; i < length; ++i) {
        uint32_t spread = 0U;
        for (unsigned bit = 0U; bit < 8U; ++bit)
            if ((data[i] & (UINT8_C(1) << bit)) != 0U) spread |= UINT32_C(1) << (2U * bit);
        accumulator += spread ^ fold;
        if (accumulator > UINT32_C(0xffff)) {
            accumulator &= UINT32_C(0xffff);
            fold ^= UINT32_C(0x1104);
        }
    }
    return accumulator;
}

static uint64_t probe_hash_bytes(uint64_t hash, const void *data, size_t length) {
    const uint8_t *bytes = data;
    for (size_t i = 0U; i < length; ++i) {
        hash ^= (uint64_t)bytes[i];
        hash *= UINT64_C(0x100000001b3);
    }
    return hash;
}

/* The deterministic hash a repeat compares: stop, retired, pc, fault address, opcode, counters. */
static uint64_t probe_hash(const db_run_result *result, const db_probe_counters *counters) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    hash = probe_hash_bytes(hash, &result->stop, sizeof result->stop);
    hash = probe_hash_bytes(hash, &result->cumulative_retired, sizeof result->cumulative_retired);
    hash = probe_hash_bytes(hash, &result->pc, sizeof result->pc);
    hash = probe_hash_bytes(hash, &result->fault_address, sizeof result->fault_address);
    hash = probe_hash_bytes(hash, &result->opcode, sizeof result->opcode);
    hash = probe_hash_bytes(hash, counters, sizeof *counters);
    return hash;
}

/* Every key the classifier reads for the stop actually reached. page and inferred stay synthetic
 * fixture-only in Phase 42: the driver emits no pc_pages, so codes 16 and 17 are unreachable here.
 * state carries the final register file so a BIOS-vector stop can say whether a handler exists. */
static void probe_emit_detail(const db_run_result *result, int budget_stop, const char *stage_name,
                              const db_snapshot *state) {
    if (budget_stop != 0) {
        /* The driver reads no host clock; the runner owns wall time, so seconds stays zero. */
        printf("{\"stage\":\"%s\",\"retired\":%" PRIu64 ",\"seconds\":0}",
               stage_name != NULL ? stage_name : PROBE_STAGES[0], result->cumulative_retired);
        return;
    }
    switch (result->stop) {
    case DB_STOP_UNSUPPORTED_OPCODE:
        printf("{\"pc\":%" PRIu32 ",\"opcode\":%u", result->pc, (unsigned)result->opcode);
        if ((result->opcode & UINT16_C(0xf000)) == UINT16_C(0xf000) && result->opcode != UINT16_C(0xfffd))
            fputs(",\"fpu\":true", stdout);
        putchar('}');
        return;
    case DB_STOP_FETCH_FAULT:
        printf("{\"fault_address\":%" PRIu32 ",\"pc\":%" PRIu32 "}", result->fault_address, result->pc);
        return;
    case DB_STOP_STORE_FAULT:
    case DB_STOP_LOAD_FAULT: {
        const char *region = probe_region(result->fault_address);
        printf("{\"fault_address\":%" PRIu32 ",\"pc\":%" PRIu32, result->fault_address, result->pc);
        if (region != NULL) printf(",\"region\":\"%s\"", region);
        putchar('}');
        return;
    }
    case DB_STOP_ILLEGAL_SLOT:
        printf("{\"pc\":%" PRIu32 ",\"opcode\":%u}", result->pc, (unsigned)result->opcode);
        return;
    case DB_STOP_MAPLE_FAULT:
        printf("{\"region\":\"maple\",\"fault_address\":%" PRIu32 "}", result->fault_address);
        return;
    case DB_STOP_AICA_FAULT:
        printf("{\"region\":\"aica\",\"fault_address\":%" PRIu32 "}", result->fault_address);
        return;
    case DB_STOP_BIOS_VECTOR: {
        /* vector is the vector word, not the sentinel PC; selector is emitted only when the call
         * reached the GD vector's function table, so a vector with no handler stays code 10. */
        const uint32_t vector = result->fault_address & UINT32_C(0xff);
        const int function_known = result->fault_address == (PROBE_BIOS_SENTINEL | PROBE_GD_VECTOR) &&
            state != NULL && state->gpr[6] == 0U;
        printf("{\"vector\":%" PRIu32 ",\"pc\":%" PRIu32, vector, result->pc);
        if (function_known != 0) printf(",\"selector\":%u", (unsigned)result->opcode);
        putchar('}');
        return;
    }
    case DB_STOP_BL1_EXCEPTION:
        /* vector is the exception event code (0x160 TRAPA, 0x800/0x820 FPU-disable); pc and
         * opcode are the faulting instruction and its word. */
        printf("{\"vector\":%" PRIu32 ",\"pc\":%" PRIu32 ",\"opcode\":%u}",
               result->fault_address, result->pc, (unsigned)result->opcode);
        return;
    case DB_STOP_SERIAL_FULL:
        fputs("{\"core_stop\":\"serial_full\"}", stdout);
        return;
    case DB_STOP_PROGRAM_RETURN:
        fputs("{\"core_stop\":\"program_return\"}", stdout);
        return;
    default:
        printf("{\"stage\":\"%s\"}", stage_name != NULL ? stage_name : PROBE_STAGES[0]);
        return;
    }
}

/* The disc's IP area begins at LBA 45000; the region area table sits at IP.BIN offset 0x3700 with
 * one 32-byte entry per region, and the retail BIOS holds the same table at ROM 0xB400. The BIOS
 * compares the entry the flash region selects. A generated BIOS has no such table (its 0xB400 is
 * deterministic filler), so the generated lane falls back to the project-authored letter block at
 * 0x3700. A sector that cannot be read leaves the check unanswered (1) rather than refusing a disc
 * the probe cannot inspect. */
#define PROBE_IP_LBA UINT32_C(45000)
#define PROBE_AREA_OFFSET UINT32_C(0x3700)
#define PROBE_AREA_ENTRY 32U
#define PROBE_AREA_BYTES 32U
#define PROBE_BIOS_AREA_BASE UINT32_C(0xB400)

/* The real table entry starts with the fixed 0e a0 09 00 header before its "For ..." text. */
static int probe_area_table(const uint8_t *bios, unsigned index) {
    const uint8_t *entry = bios + PROBE_BIOS_AREA_BASE + index * PROBE_AREA_ENTRY;
    return entry[0] == 0x0eU && entry[1] == 0xa0U && entry[2] == 0x09U && entry[3] == 0x00U;
}

static int probe_region_matches(dbdisc_image *image, const char *region, const uint8_t *bios) {
    uint8_t sector[DB_SECTOR_USER_BYTES];
    const unsigned index = region[0] == 'j' ? 0U : region[0] == 'u' ? 1U : 2U;
    const uint32_t offset = PROBE_AREA_OFFSET + index * PROBE_AREA_ENTRY;
    const uint32_t lba = PROBE_IP_LBA + offset / DB_SECTOR_USER_BYTES;
    if (dbdisc_read_sector(image, lba, DB_SECTOR_USER_2048, sector, sizeof sector) != DB_SECTOR_OK)
        return 1;
    const uint8_t *disc = sector + (offset % DB_SECTOR_USER_BYTES);
    if (probe_area_table(bios, index) != 0) {
        const uint8_t *expected = bios + PROBE_BIOS_AREA_BASE + index * PROBE_AREA_ENTRY;
        for (unsigned i = 0U; i < PROBE_AREA_ENTRY; ++i)
            if (disc[i] != expected[i]) return 0;
        return 1;
    }
    const uint8_t letter = index == 0U ? (uint8_t)'J' : index == 1U ? (uint8_t)'U' : (uint8_t)'E';
    /* The generated disc writes one 32-byte block holding every region letter at PROBE_AREA_OFFSET;
     * only the real-BIOS table path uses the per-region entry stride. */
    const uint8_t *block = sector + (PROBE_AREA_OFFSET % DB_SECTOR_USER_BYTES);
    for (unsigned i = 0U; i < PROBE_AREA_BYTES; ++i)
        if (block[i] == letter) return 1;
    return 0;
}

static void probe_emit_handoff(const probe_handoff *handoff) {
    printf(",\"handoff\":{\"ipbin_pc\":");
    if (handoff->ipbin_pc_found != 0) printf("%" PRIu32, handoff->ipbin_pc);
    else fputs("null", stdout);
    printf(",\"first_read_pc\":");
    if (handoff->first_read_pc_found != 0) printf("%" PRIu32, handoff->first_read_pc);
    else fputs("null", stdout);
    printf(",\"ipbin_magic\":%s,\"ipbin_read\":%s,\"bootstrap_read\":%s}",
           handoff->ipbin_magic != 0 ? "true" : "false",
           handoff->ipbin_read != 0 ? "true" : "false",
           handoff->bootstrap_read != 0 ? "true" : "false");
}

static void probe_emit_frame(const probe_frame *frame, db_stop stop) {
    const probe_frame_geometry *g = &frame->geometry;
    printf(",\"frame\":{\"width\":%" PRIu32 ",\"height\":%" PRIu32 ",\"bpp\":%" PRIu32
           ",\"stride\":%" PRIu32 ",\"address\":%" PRIu32 ",\"format\":\"%s\""
           ",\"native_hash\":\"%016" PRIx64 "\",\"bios_identity\":\"%016" PRIx64 "\""
           ",\"media_hash\":\"%016" PRIx64 "\",\"frame_index\":0,\"stop_reason\":\"%s\""
           ",\"non_uniform\":%s,\"uniform_value\":",
           g->width, g->height, g->bpp, g->stride, g->address, g->format, frame->native_hash,
           frame->bios_identity, frame->media_hash, STOP_NAMES[stop],
           frame->non_uniform != 0 ? "true" : "false");
    if (frame->non_uniform != 0) fputs("null", stdout);
    else printf("%" PRIu32, frame->uniform_value);
    printf(",\"fb_r_ctrl\":%" PRIu32 ",\"fb_r_cfg2\":%" PRIu32 ",\"fb_r_sof1\":%" PRIu32
           ",\"fb_r_sof2\":%" PRIu32 ",\"fb_w_sof1\":%" PRIu32 ",\"fb_r_size\":%" PRIu32
           ",\"spg_control\":%" PRIu32 ",\"spg_load\":%" PRIu32 ",\"fb_line_double\":%s"
           ",\"field_count\":%" PRIu32 ",\"field_lines\":%" PRIu32 ",\"field_basis\":\"%s\"}",
           frame->fb_r_ctrl, frame->fb_r_cfg2, frame->fb_r_sof1, frame->fb_r_sof2, frame->fb_w_sof1,
           frame->fb_r_size, frame->spg_control, frame->spg_load,
           g->line_double != 0 ? "true" : "false", g->field_count, g->field_lines, g->field_basis);
}

/* The optional trace and watch objects appear only when their options were given, so every other
 * report stays byte-for-byte the schema it was. */
static void probe_emit_trace(const probe_trace *trace) {
    if (trace->hit == 0) {
        fputs(",\"trace\":null", stdout);
        return;
    }
    printf(",\"trace\":{\"pc\":%" PRIu32 ",\"retired\":%" PRIu64 ",\"pr\":%" PRIu32,
           trace->pc, trace->retired, trace->pr);
    for (unsigned i = 0U; i < 16U; ++i) printf(",\"r%u\":%" PRIu32, i, trace->gpr[i]);
    printf(",\"word_address\":");
    if (trace->word_requested != 0) printf("%" PRIu32, trace->word_address);
    else fputs("null", stdout);
    printf(",\"word\":");
    if (trace->word_read != 0) printf("%" PRIu32, trace->word);
    else fputs("null", stdout);
    if (trace->g1_set) printf(",\"word_reads\":%u", trace->word_reads);
    /* The nested g1 object appears only for --trace-g1, so every other report keeps its schema. */
    if (trace->g1_set != 0) {
        printf(",\"g1\":{\"packet_size\":%" PRIu32 ",\"packet\":[", trace->g1_packet_size);
        for (unsigned i = 0U; i < 12U; ++i) printf("%s%" PRIu32, i == 0U ? "" : ",", trace->g1_packet[i]);
        printf("],\"phase\":%" PRIu32 ",\"status\":%" PRIu32 "}", trace->g1_phase, trace->g1_status);
    }
    putchar('}');
}

/* Single-step counter deltas distinguish consecutive accesses to the same register. */
#define PROBE_EVENT_LIMIT 4096U
typedef struct probe_event {
    uint64_t retired;
    uint32_t pc, address, size, packet[12], phase, status, value;
    int write, value_known;
} probe_event;

static probe_event probe_events[PROBE_EVENT_LIMIT];
static unsigned probe_event_count;

static int probe_observe_event(db_machine *machine, const db_snapshot *before,
                               uint32_t status_before, db_probe_counters *previous) {
    db_probe_counters now;
    if (db_get_probe_counters(machine, &now) != DB_OK) return -1;
    const uint32_t reads = now.g1_reads - previous->g1_reads;
    const uint32_t writes = now.g1_commands - previous->g1_commands;
    if (reads == 0U && writes == 0U) return 0;
    if (reads + writes != 1U || probe_event_count == PROBE_EVENT_LIMIT) return -1;
    probe_event *event = &probe_events[probe_event_count++];
    event->retired = before->retired;
    /* Interrupt entry can redirect the fetch before a single step retires. G1 loads
     * and stores advance by two bytes unless they execute in a pending delay slot. */
    db_snapshot after;
    if (db_inspect(machine, &after) != DB_OK || after.retired != before->retired + 1U) return -1;
    event->pc = before->pending_branch ? before->pc : after.pc - 2U;
    event->write = writes != 0U;
    event->address = (event->write ? now.last_device_write : now.last_device_read) & 0x1fffffffU;
    event->size = db_gd_probe_packet_size(machine);
    event->phase = db_gd_probe_phase(machine);
    event->status = db_gd_probe_status(machine);
    for (unsigned i = 0U; i < 12U; ++i) event->packet[i] = db_gd_probe_packet_word(machine, i);
    if (event->write && event->address == 0x005f7080U && event->size >= 2U &&
        event->size <= 12U && probe_event_count > 1U &&
        event->size == probe_events[probe_event_count - 2U].size + 2U) {
        event->value = event->packet[event->size - 2U] | (event->packet[event->size - 1U] << 8U);
        event->value_known = 1;
    } else if (!event->write && (event->address == 0x005f7018U || event->address == 0x005f709cU)) {
        /* A drive deadline can change the status after the guest's load retires. */
        event->value = status_before;
        event->value_known = 1;
    }
    *previous = now;
    return 0;
}

static void probe_emit_events(void) {
    fputs(",\"g1_events\":[", stdout);
    for (unsigned i = 0U; i < probe_event_count; ++i) {
        const probe_event *event = &probe_events[i];
        printf("%s{\"pc\":%u,\"retired\":%" PRIu64 ",\"address\":%u,\"write\":%d,"
               "\"size\":%u,\"phase\":%u,\"status\":%u,\"value\":",
               i == 0U ? "" : ",", event->pc, event->retired, event->address, event->write,
               event->size, event->phase, event->status);
        if (event->value_known) printf("%u", event->value);
        else fputs("null", stdout);
        fputs(",\"packet\":[", stdout);
        for (unsigned j = 0U; j < 12U; ++j) printf("%s%u", j == 0U ? "" : ",", event->packet[j]);
        fputs("]}", stdout);
    }
    putchar(']');
}

static void probe_emit_watch(const probe_watch *watch) {
    if (watch->active == 0) {
        fputs(",\"watch\":null", stdout);
        return;
    }
    printf(",\"watch\":{\"address\":%" PRIu32 ",\"initial\":%" PRIu32 ",\"final\":%" PRIu32
           ",\"change_count\":%u,\"first\":",
           watch->address, watch->initial, watch->final, watch->changes);
    if (watch->first_recorded != 0)
        printf("{\"retired\":%" PRIu64 ",\"pc\":%" PRIu32 ",\"value\":%" PRIu32 "}",
               watch->first.retired, watch->first.pc, watch->first.value);
    else
        fputs("null", stdout);
    fputs(",\"changes\":[", stdout);
    const unsigned shown = watch->changes < PROBE_WATCH_MAX ? watch->changes : PROBE_WATCH_MAX;
    for (unsigned i = 0U; i < shown; ++i) {
        const unsigned index = (watch->next - shown + i) % PROBE_WATCH_MAX;
        printf("%s{\"retired\":%" PRIu64 ",\"pc\":%" PRIu32 ",\"value\":%" PRIu32 "}",
               i == 0U ? "" : ",", watch->entry[index].retired, watch->entry[index].pc,
               watch->entry[index].value);
    }
    fputs("]}", stdout);
}

static void probe_emit(const probe_options *options, const probe_stage_state *stages,
                       const probe_handoff *handoff, const probe_frame *frame,
                       const db_run_result *result, const db_snapshot *state,
                       const db_probe_counters *counters, int have_disc,
                       const char *container, uint32_t tracks, int returned, int budget_stop,
                       const char *flash_label, const char *region, uint32_t security_state,
                       uint32_t security_computed, uint32_t security_expected, int identical,
                       const probe_trace *trace, const probe_watch *watch) {
    const int furthest = probe_furthest(stages);
    const char *stage_name = furthest >= 0 ? PROBE_STAGES[furthest] : NULL;
    const char *status = returned != 0 ? "returned" : frame->captured != 0 ? "frame" : "guest-stop";
    probe_head(status, stage_name);
    printf(",\"stage_index\":%d,\"stage_history\":[", furthest);
    int first = 1;
    for (int i = 0; i < PROBE_STAGE_COUNT; ++i) {
        if (stages->reached[i] == 0) continue;
        printf("%s{\"stage\":\"%s\",\"retired\":%" PRIu64 "}", first != 0 ? "" : ",", PROBE_STAGES[i],
               stages->retired[i]);
        first = 0;
    }
    printf("],\"stop\":%d,\"stop_name\":\"%s\",\"retired\":%" PRIu64 ",\"pc\":%" PRIu32
           ",\"fault_address\":%" PRIu32 ",\"opcode\":%u,\"detail\":",
           (int)result->stop, STOP_NAMES[result->stop], result->cumulative_retired, result->pc,
           result->fault_address, (unsigned)result->opcode);
    probe_emit_detail(result, budget_stop, stage_name, state);
    printf(",\"events\":{\"syscalls\":[%u,%u,%u,%u,%u,%u],\"g1_commands\":%u,\"g1_reads\":%u,"
           "\"pvr_writes\":%u,\"ta_writes\":%u,\"dma_starts\":%u,\"dma_completions\":%u,"
           "\"interrupts\":[%u,%u,%u],\"flash_reads\":%u,\"flash_writes\":%u,"
           "\"last_device_read\":%u,\"last_device_write\":%u}",
           counters->syscalls[0], counters->syscalls[1], counters->syscalls[2], counters->syscalls[3],
           counters->syscalls[4], counters->syscalls[5], counters->g1_commands, counters->g1_reads,
           counters->pvr_writes, counters->ta_writes, counters->dma_starts, counters->dma_completions,
           counters->interrupts[0], counters->interrupts[1], counters->interrupts[2],
           counters->flash_reads, counters->flash_writes, counters->last_device_read,
           counters->last_device_write);
    printf(",\"firmware\":{\"present\":true,\"size_ok\":true,\"flash\":\"%s\",\"source\":\"%s\","
           "\"region\":\"%s\",\"state\":\"valid\"}"
           ",\"security\":{\"state\":%" PRIu32 ",\"computed\":%" PRIu32 ",\"expected\":%" PRIu32 "}"
           ",\"disc\":{\"present\":%s,\"container\":\"%s\",\"tracks\":%" PRIu32 "}",
           flash_label, options->flash_source, region, security_state, security_computed,
           security_expected, have_disc != 0 ? "true" : "false", container, tracks);
    probe_emit_handoff(handoff);
    if (frame->captured != 0) probe_emit_frame(frame, result->stop);
    if (options->trace_set != 0) probe_emit_trace(trace);
    if (options->trace_events != 0) probe_emit_events();
    if (options->watch_set != 0) probe_emit_watch(watch);
    printf(",\"determinism\":{\"repeats\":%" PRIu32 ",\"identical\":%s}}\n",
           options->repeat, identical != 0 ? "true" : "false");
}

/* The S0 self-check reads one flash byte, and db_read_memory counts it like a guest read. Subtracting
 * the baseline captured right after S0 reports only guest activity; the last-access addresses are
 * observations rather than counters and stay as measured. */
static void probe_counters_subtract(db_probe_counters *counters, const db_probe_counters *baseline) {
    for (unsigned i = 0U; i < 6U; ++i) counters->syscalls[i] -= baseline->syscalls[i];
    counters->g1_commands -= baseline->g1_commands;
    counters->g1_reads -= baseline->g1_reads;
    counters->pvr_writes -= baseline->pvr_writes;
    counters->ta_writes -= baseline->ta_writes;
    counters->dma_starts -= baseline->dma_starts;
    counters->dma_completions -= baseline->dma_completions;
    for (unsigned i = 0U; i < 3U; ++i) counters->interrupts[i] -= baseline->interrupts[i];
    counters->flash_reads -= baseline->flash_reads;
    counters->flash_writes -= baseline->flash_writes;
}

/* Captures the traced register file, the saved PR and the requested word at a chunk boundary. */
static void probe_trace_capture(db_machine *machine, const probe_options *options, probe_trace *trace,
                                uint64_t retired, const db_snapshot *state) {
    trace->hit = 1;
    trace->pc = state->pc;
    trace->retired = retired;
    for (unsigned i = 0U; i < 16U; ++i) trace->gpr[i] = state->gpr[i];
    trace->pr = db_boot_probe_pr(machine);
    /* The word is read only when --trace-word was given; a --trace-g1-only run never reads address 0. */
    trace->word_requested = options->trace_word_set;
    if (options->trace_word_set != 0) {
        uint8_t bytes[4];
        ++trace->word_reads;
        trace->word_address = options->trace_word;
        if (db_read_memory(machine, options->trace_word, bytes, sizeof bytes) == DB_OK) {
            trace->word_read = 1;
            trace->word = probe_le32(bytes);
        }
    }
    if (options->g1_set != 0) {
        trace->g1_set = 1;
        trace->g1_packet_size = db_gd_probe_packet_size(machine);
        for (unsigned i = 0U; i < 12U; ++i) trace->g1_packet[i] = db_gd_probe_packet_word(machine, i);
        trace->g1_phase = db_gd_probe_phase(machine);
        trace->g1_status = db_gd_probe_status(machine);
    }
}

/* Records the watched word's first value and every change at a boundary; a write is named by the
 * retired count and PC of the first boundary after it. */
static void probe_watch_observe(db_machine *machine, const probe_options *options, probe_watch *watch,
                                uint64_t retired, uint32_t pc) {
    if (options->watch_set == 0) return;
    uint8_t bytes[4];
    if (db_read_memory(machine, options->watch_word, bytes, sizeof bytes) != DB_OK) return;
    const uint32_t value = probe_le32(bytes);
    if (watch->active == 0) {
        watch->active = 1;
        watch->address = options->watch_word;
        watch->initial = value;
        watch->final = value;
        return;
    }
    if (value == watch->final) return;
    watch->final = value;
    if (watch->first_recorded == 0) {
        watch->first_recorded = 1;
        watch->first.retired = retired;
        watch->first.pc = pc;
        watch->first.value = value;
    }
    const unsigned index = watch->next % PROBE_WATCH_MAX;
    watch->entry[index].retired = retired;
    watch->entry[index].pc = pc;
    watch->entry[index].value = value;
    ++watch->next;
    ++watch->changes;
}

/* One run from the current state: chunk db_run, update the predicates at every chunk boundary and
 * stop at the first guest stop or the current stage's retired cap. baseline receives the counter
 * snapshot taken after the S0 self-check. Returns 0 or -1 on a core error. */
static int probe_run_once(db_machine *machine, read_log *log, const probe_options *options,
                          probe_stage_state *stages, probe_handoff *handoff, db_run_result *final,
                          int *budget_stop, db_probe_counters *baseline, probe_trace *trace,
                          probe_watch *watch) {
    memset(stages, 0, sizeof *stages);
    memset(handoff, 0, sizeof *handoff);
    memset(final, 0, sizeof *final);
    *budget_stop = 0;
    if (probe_firmware_mapped(machine) != 0) probe_stage_reach(stages, 0, 0U);
    if (db_get_probe_counters(machine, baseline) != DB_OK) return -1;
    db_probe_counters previous = *baseline;
    for (;;) {
        db_snapshot snapshot;
        if (db_inspect(machine, &snapshot) != DB_OK) return -1;
        const uint32_t start_pc = snapshot.pc;
        probe_handoff_observe(handoff, start_pc);
        /* The P1/P2 aliases normalize through the physical mask, exactly as probe_handoff_observe
         * does, so --trace-pc and --trace-range accept either spelling of the same address. A range
         * capture is the plan's guarantee that a boundary lands inside a short poll loop whose exact
         * instruction the budget would otherwise step over. */
        const uint32_t trace_physical = start_pc & UINT32_C(0x1fffffff);
        const int trace_match = options->trace_range_set != 0
            ? (trace_physical >= (options->trace_lo & UINT32_C(0x1fffffff)) &&
               trace_physical <= (options->trace_hi & UINT32_C(0x1fffffff)))
            : (trace_physical == (options->trace_pc & UINT32_C(0x1fffffff)));
        if (trace != NULL && options->trace_set != 0 && trace_match) {
            /* The first hit is captured and, unless --trace-last was given, the run stops there.
             * --trace-last overwrites the capture at every hit, so the last hit before the budget
             * is the state the loop was in when it stopped. */
            probe_trace_capture(machine, options, trace, snapshot.retired, &snapshot);
            if (options->trace_last == 0) {
                final->stop = DB_STOP_BUDGET;
                final->cumulative_retired = snapshot.retired;
                final->pc = snapshot.pc;
                *budget_stop = 1;
                return 0;
            }
        }
        probe_watch_observe(machine, options, watch, snapshot.retired, start_pc);
        const uint64_t start_retired = snapshot.retired;
        const int current = probe_furthest(stages);
        uint32_t chunk = options->budget;
        int has_cap = 0;
        uint64_t cap = 0U;
        for (unsigned i = 0U; i < options->stage_budget_count; ++i) {
            if (options->stage_budget[i].index != current) continue;
            has_cap = 1;
            cap = stages->retired[current] + (uint64_t)options->stage_budget[i].value;
        }
        /* A quiet guest may never exhaust the event buffer. Bound the whole trace
         * even when the caller omitted a stage budget. */
        if (options->trace_events && (!has_cap || cap > UINT64_C(2000000000))) {
            has_cap = 1;
            cap = UINT64_C(2000000000);
        }
        if (has_cap != 0) {
            if (start_retired >= cap) {
                final->stop = DB_STOP_BUDGET;
                final->cumulative_retired = start_retired;
                final->pc = snapshot.pc;
                *budget_stop = 1;
                return 0;
            }
            const uint64_t remaining = cap - start_retired;
            if (remaining < (uint64_t)chunk) chunk = (uint32_t)remaining;
        }
        if (chunk == 0U) chunk = 1U;
        const uint32_t status_before = options->trace_events ? db_gd_probe_status(machine) : 0U;
        if (db_run(machine, chunk, final) != DB_OK) return -1;
        if (options->trace_events && probe_observe_event(machine, &snapshot, status_before, &previous) != 0)
            return -1;
        probe_handoff_observe(handoff, final->pc);
        if (final->retired > 0U && start_pc == DB_BOOT_RESET_PC)
            probe_stage_reach(stages, 1, start_retired + 1U);
        probe_update_stages(machine, log, stages, final->cumulative_retired, final->pc);
        if (final->stop != DB_STOP_BUDGET) return 0;
        if (has_cap != 0 && final->cumulative_retired >= cap) {
            final->stop = DB_STOP_BUDGET;
            *budget_stop = 1;
            return 0;
        }
    }
}

/* The probe path: firmware first (refused by name before any file), then the disc, then one
 * schema:2 observation. A missing BIOS is named without touching the disc or the flash. */
static int run_probe(const char *path, uint32_t base, uint32_t sector_size,
                     const probe_options *options) {
    if (options->bios == NULL) return probe_refused_token("firmware_missing");
    if (options->flash == NULL) return probe_refused_token("flash_absent");
    /* One extra byte per span is the oversize sentinel; the core receives only the first bytes. */
    static uint8_t bios[DB_BIOS_BYTES + 1U];
    static uint8_t flash[DB_FLASH_BYTES + 1U];
    int read = read_exact(options->bios, bios, DB_BIOS_BYTES);
    if (read == -1) return probe_refused_token("firmware_unreadable");
    if (read == 1) return probe_refused_token("firmware_size");
    read = read_exact(options->flash, flash, DB_FLASH_BYTES);
    if (read == -1) return probe_refused_token("firmware_unreadable");
    if (read == 1) return probe_refused_token("firmware_size");
    /* An erased or non-retail factory identity never reaches IP.BIN; a blank flash is named, not
     * silently accepted as an all-0xFF image. */
    if (flash[0x1A000] == 0xffU || flash[0x1A001] == 0xffU ||
        (flash[0x1A002] != '0' && flash[0x1A002] != '1' && flash[0x1A002] != '2'))
        return probe_refused_token("flash_blank");
    const char *region = flash[0x1A002] == '0' ? "jp" : flash[0x1A002] == '1' ? "us" : "eu";
    const char *flash_label = "supplied";

    dbdisc_image image;
    dbdisc_reason reason = DBDISC_NONE;
    int have_disc = 0;
    if (path != NULL) {
        const dbdisc_status opened = sector_size == 0U
            ? dbdisc_open(path, &image, &reason)
            : dbdisc_open_image(path, base, sector_size, &image, &reason);
        if (opened == DBDISC_REFUSED) return probe_refused_token(dbdisc_reason_name(reason));
        if (opened != DBDISC_OK) return probe_harness(NULL, "open");
        have_disc = 1;
    }
    if (have_disc != 0 && probe_region_matches(&image, region, bios) == 0) {
        dbdisc_close(&image);
        return probe_refused_token("flash_region_mismatch");
    }

    db_machine *machine = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, &machine) != DB_OK) {
        if (have_disc != 0) dbdisc_close(&image);
        return probe_harness(NULL, "create");
    }
    if (db_set_firmware(machine, bios, flash) != DB_OK) {
        db_destroy(machine);
        if (have_disc != 0) dbdisc_close(&image);
        return probe_harness(NULL, "firmware");
    }
    static read_log log;
    log.image = have_disc != 0 ? &image : NULL;
    log.count = 0U;
    log.success = 0U;
    log.ipbin = 0U;
    log.bootstrap = 0U;
    log.media_hash = PROBE_FRAME_FNV_OFFSET;
    uint32_t tracks = 0U;
    if (have_disc != 0) {
        db_disc_layout layout;
        if (dbdisc_layout(&image, &layout) != DBDISC_OK) {
            db_destroy(machine);
            dbdisc_close(&image);
            return probe_harness(NULL, "layout");
        }
        tracks = layout.track_count;
        if (db_set_sector_reader(machine, logging_read, &log, &layout) != DB_OK) {
            db_destroy(machine);
            dbdisc_close(&image);
            return probe_harness(NULL, "reader");
        }
    }

    probe_stage_state stages, first_stages;
    probe_handoff handoff, first_handoff;
    probe_frame frame, first_frame;
    probe_trace trace, first_trace;
    probe_watch watch, first_watch;
    db_run_result result, first_result;
    db_snapshot state, first_state;
    db_probe_counters counters, guest_counters, baseline, first_counters;
    uint64_t first_hash = 0U;
    int identical = 1;
    int first_budget_stop = 0;
    memset(&first_handoff, 0, sizeof first_handoff);
    memset(&first_frame, 0, sizeof first_frame);
    memset(&first_trace, 0, sizeof first_trace);
    memset(&first_watch, 0, sizeof first_watch);
    /* The first repeat always fills these; zeroing them says so to GCC's maybe-uninitialized check. */
    memset(&first_stages, 0, sizeof first_stages);
    memset(&first_result, 0, sizeof first_result);
    memset(&first_state, 0, sizeof first_state);
    memset(&first_counters, 0, sizeof first_counters);
    for (uint32_t run = 0U; run < options->repeat; ++run) {
        if (run != 0U && db_reset(machine) != DB_OK) {
            db_destroy(machine);
            if (have_disc != 0) dbdisc_close(&image);
            return probe_harness(NULL, "reset");
        }
        log.count = 0U;
        log.success = 0U;
        log.ipbin = 0U;
        log.bootstrap = 0U;
        log.media_hash = PROBE_FRAME_FNV_OFFSET;
        int budget_stop = 0;
        memset(&trace, 0, sizeof trace);
        memset(&watch, 0, sizeof watch);
        if (probe_run_once(machine, &log, options, &stages, &handoff, &result, &budget_stop,
                           &baseline, &trace, &watch) != 0) {
            db_destroy(machine);
            if (have_disc != 0) dbdisc_close(&image);
            return probe_harness(NULL, probe_event_count == PROBE_EVENT_LIMIT ? "trace_overflow" : "run");
        }
        if (db_get_probe_counters(machine, &counters) != DB_OK) {
            db_destroy(machine);
            if (have_disc != 0) dbdisc_close(&image);
            return probe_harness(NULL, "counters");
        }
        guest_counters = counters;
        probe_counters_subtract(&guest_counters, &baseline);
        if (db_inspect(machine, &state) != DB_OK) {
            db_destroy(machine);
            if (have_disc != 0) dbdisc_close(&image);
            return probe_harness(NULL, "run");
        }
        probe_capture_frame(machine, &frame);
        const uint64_t hash = probe_hash(&result, &guest_counters);
        if (run == 0U) {
            first_hash = hash;
            first_stages = stages;
            first_handoff = handoff;
            first_frame = frame;
            first_result = result;
            first_state = state;
            first_counters = guest_counters;
            first_budget_stop = budget_stop;
            first_trace = trace;
            first_watch = watch;
        } else if (hash != first_hash || frame.captured != first_frame.captured ||
                   frame.native_hash != first_frame.native_hash ||
                   frame.non_uniform != first_frame.non_uniform) {
            identical = 0;
        }
    }
    probe_handoff_finalize(machine, &log, &first_handoff);
    if (first_frame.captured != 0) {
        first_frame.bios_identity = logging_hash(PROBE_FRAME_FNV_OFFSET, bios, DB_BIOS_BYTES);
        first_frame.media_hash = log.media_hash;
        if (first_frame.non_uniform != 0)
            probe_stage_reach(&first_stages, 6, first_result.cumulative_retired);
    }

    const int furthest = probe_furthest(&first_stages);
    const char *container = path == NULL ? "none" : sector_size == UINT32_C(2048) ? "iso"
        : sector_size == UINT32_C(2352) ? "raw" : "gdi";
    /* The security object is host-observed evidence: the state the guest left in SB_SECUR_STATE,
     * the sum recomputed over the same BIOS bytes, and the little-endian trailer the image stores.
     * A failed checksum is named security_mismatch by the classifier, never a boot. */
    uint8_t security_bytes[4] = {0U, 0U, 0U, 0U};
    uint32_t security_state = 0U;
    if (db_read_memory(machine, UINT32_C(0xa05f74ec), security_bytes, sizeof security_bytes) == DB_OK)
        security_state = (uint32_t)security_bytes[0] | ((uint32_t)security_bytes[1] << 8U) |
            ((uint32_t)security_bytes[2] << 16U) | ((uint32_t)security_bytes[3] << 24U);
    const uint32_t security_computed = probe_g1_checksum(bios, (size_t)DB_BIOS_BYTES - 2U);
    const uint32_t security_expected = (uint32_t)bios[DB_BIOS_BYTES - 2U] |
        ((uint32_t)bios[DB_BIOS_BYTES - 1U] << 8U);
    int code = first_result.stop == DB_STOP_PROGRAM_RETURN ? 0 : 4;
    if (identical == 0) {
        probe_head("harness-failure", furthest >= 0 ? PROBE_STAGES[furthest] : NULL);
        printf(",\"stage_index\":%d,\"stage_history\":[],\"detail\":{", furthest);
        if (furthest >= 0) printf("\"stage\":\"%s\",", PROBE_STAGES[furthest]);
        printf("\"core_stop\":\"nondeterministic\"}}\n");
        code = 5;
    } else {
        probe_emit(options, &first_stages, &first_handoff, &first_frame, &first_result, &first_state,
                   &first_counters, have_disc, container, tracks,
                   first_result.stop == DB_STOP_PROGRAM_RETURN, first_budget_stop, flash_label, region,
                   security_state, security_computed, security_expected, identical, &first_trace,
                   &first_watch);
    }
    db_destroy(machine);
    if (have_disc != 0) dbdisc_close(&image);
    return code;
}
#endif

static void serial_json(db_machine *machine) {
    uint8_t serial[DB_SERIAL_CAPACITY];
    db_serial_snapshot drained;
    (void)fputs(",\"serial_hex\":\"", stdout);
    if (db_drain_serial(machine, serial, sizeof(serial), &drained) == DB_OK)
        for (uint32_t i = 0U; i < drained.copied; ++i) printf("%02x", (unsigned)serial[i]);
    (void)fputc('"', stdout);
}

static int number(const char *text, uint32_t *out) {
    if (text == NULL || text[0] < '0' || text[0] > '9') return 0;
    char *end = NULL;
    errno = 0;
    const unsigned long long value = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

static void head(const char *status, const char *stage) {
    printf("{\"schema\":1,\"status\":\"%s\",\"stage\":\"%s\",\"profile\":\"%s\",\"api_revision\":%" PRIu32
           ",\"build_identity\":\"%s\"",
           status, stage, DB_DISC_PROFILE_ID, DB_API_REVISION, db_build_identity());
}

static int refused(const char *stage, dbdisc_reason reason) {
    head("refused", stage);
    printf(",\"reason\":\"%s\"}\n", dbdisc_reason_name(reason));
    return 3;
}

static int harness(const char *stage) {
    head("harness-failure", stage);
    puts("}");
    return 5;
}

/* Decimal digits only, at most ten, at most the 32-bit maximum; a leading zero is plain decimal. */
static int decimal(const char *text, uint32_t *out) {
    uint64_t value = 0U;
    size_t length = strlen(text);
    if (length == 0U || length > 10U) return 0;
    for (size_t i = 0U; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') return 0;
        value = value * 10U + (uint64_t)(text[i] - '0');
    }
    if (value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

/* An argument refusal is schema 2 once probe mode is selected and schema 1 otherwise. */
static int arguments_refused(int probe_mode) {
#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
    if (probe_mode != 0) return probe_refused_token("arguments");
#else
    (void)probe_mode;
#endif
    return refused("arguments", DBDISC_ARGUMENTS);
}

#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
/* NAME=N, where NAME is one ladder spelling and N is plain decimal digits. */
static int probe_parse_stage_budget(const char *text, int *index, uint32_t *value) {
    const char *equals = strchr(text, '=');
    if (equals == NULL) return 0;
    const size_t length = (size_t)(equals - text);
    char name[32];
    if (length == 0U || length >= sizeof name) return 0;
    memcpy(name, text, length);
    name[length] = '\0';
    const int found = probe_stage_index(name);
    if (found < 0 || !decimal(equals + 1, value)) return 0;
    *index = found;
    return 1;
}
#endif

int main(int argc, char **argv) {
    const char *path = NULL;
    uint32_t budget = DB_MAX_BUDGET, base = 0U, sector_size = 0U;
    unsigned seen = 0U;
#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
    probe_options probe;
    int probe_selected = 0;
    int stage_seen[PROBE_STAGE_COUNT] = {0};
    memset(&probe, 0, sizeof probe);
    probe.budget = DB_MAX_BUDGET;
    probe.repeat = 1U;
#else
    const int probe_selected = 0;
#endif
    for (int i = 1; i < argc; i += 2) {
        unsigned flag = 0U;
#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
        if (strcmp(argv[i], "--trace-events") == 0) {
            flag = 32768U;
            probe_selected = 1;
            probe.trace_events = 1;
            --i;
        } else if (strcmp(argv[i], "--trace-g1") == 0) {
            /* A bare attachment flag: it takes no value, so the fixed two-token step is rewound. */
            flag = 16384U;
            probe_selected = 1;
            probe.g1_set = 1;
            --i;
        } else
#endif
        {
        if (i + 1 >= argc) return arguments_refused(probe_selected);
        if (strcmp(argv[i], "--disc") == 0) { flag = 1U; path = argv[i + 1]; }
        else if (strcmp(argv[i], "--budget") == 0) {
            flag = 2U;
            if (!number(argv[i + 1], &budget) || budget == 0U || budget > DB_MAX_BUDGET)
                return arguments_refused(probe_selected);
        } else if (strcmp(argv[i], "--iso") == 0) { flag = 4U; path = argv[i + 1]; sector_size = 2048U; }
        else if (strcmp(argv[i], "--raw") == 0) { flag = 8U; path = argv[i + 1]; sector_size = 2352U; }
        else if (strcmp(argv[i], "--base-lba") == 0) {
            flag = 16U;
            if (!decimal(argv[i + 1], &base)) return arguments_refused(probe_selected);
        }
#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
        else if (strcmp(argv[i], "--bios") == 0) { flag = 32U; probe.bios = argv[i + 1]; probe_selected = 1; }
        else if (strcmp(argv[i], "--flash") == 0) { flag = 64U; probe.flash = argv[i + 1]; probe_selected = 1; }
        else if (strcmp(argv[i], "--flash-source") == 0) {
            flag = 256U;
            probe_selected = 1;
            if (strcmp(argv[i + 1], "owner") != 0 && strcmp(argv[i + 1], "generated") != 0)
                return probe_refused_token("arguments");
            probe.flash_source = argv[i + 1];
        }
        else if (strcmp(argv[i], "--repeat") == 0) {
            flag = 128U;
            probe_selected = 1;
            uint32_t value = 0U;
            if (!number(argv[i + 1], &value) || value < 1U || value > 8U)
                return probe_refused_token("arguments");
            probe.repeat = value;
        } else if (strcmp(argv[i], "--stage-budget") == 0) {
            probe_selected = 1;
            int index = 0;
            uint32_t value = 0U;
            if (!probe_parse_stage_budget(argv[i + 1], &index, &value))
                return probe_refused_token("arguments");
            if (stage_seen[index] != 0) {
                char token[64];
                (void)snprintf(token, sizeof token, "duplicate_stage_budget:%s", PROBE_STAGES[index]);
                return probe_refused_token(token);
            }
            stage_seen[index] = 1;
            probe.stage_budget[probe.stage_budget_count].index = index;
            probe.stage_budget[probe.stage_budget_count].value = value;
            ++probe.stage_budget_count;
        } else if (strcmp(argv[i], "--trace-pc") == 0) {
            flag = 512U;
            probe_selected = 1;
            if (!number(argv[i + 1], &probe.trace_pc)) return probe_refused_token("arguments");
        } else if (strcmp(argv[i], "--trace-range") == 0) {
            /* LO and HI are two values, so the loop's fixed two-token step is advanced by one. */
            flag = 8192U;
            probe_selected = 1;
            if (i + 2 >= argc || !number(argv[i + 1], &probe.trace_lo) ||
                !number(argv[i + 2], &probe.trace_hi) || probe.trace_lo > probe.trace_hi)
                return probe_refused_token("arguments");
            ++i;
        } else if (strcmp(argv[i], "--trace-word") == 0) {
            flag = 1024U;
            probe_selected = 1;
            probe.trace_word_set = 1;
            if (!number(argv[i + 1], &probe.trace_word)) return probe_refused_token("arguments");
        } else if (strcmp(argv[i], "--watch-word") == 0) {
            flag = 2048U;
            probe_selected = 1;
            if (!number(argv[i + 1], &probe.watch_word)) return probe_refused_token("arguments");
        } else if (strcmp(argv[i], "--trace-last") == 0) {
            flag = 4096U;
            probe_selected = 1;
            uint32_t value = 0U;
            if (!number(argv[i + 1], &value)) return probe_refused_token("arguments");
            probe.trace_last = value != 0U ? 1 : 0;
        }
#endif
        else return arguments_refused(probe_selected);
        }
        if (flag != 0U && (seen & flag) != 0U) return arguments_refused(probe_selected);
        seen |= flag;
    }
#ifdef DREAMBLAST_ENABLE_RETAIL_PROBE
    if (probe_selected != 0) {
        const unsigned probe_sources = seen & 13U;
        if ((probe_sources & (probe_sources - 1U)) != 0U) return probe_refused_token("arguments");
        if ((seen & 16U) != 0U && (seen & 1U) != 0U) return probe_refused_token("arguments");
        if ((probe_sources & 12U) != 0U && (seen & 16U) == 0U)
            return probe_refused_token("base_lba_missing");
        /* --flash-source is required with --flash and refused without it; the source is never
         * inferred from the presence of --flash. */
        if (((seen & 64U) != 0U) != ((seen & 256U) != 0U)) return probe_refused_token("arguments");
        /* The trace prints the register file, the optional word and the optional G1 observation, so
         * --trace-word and --trace-g1 are attachments that each require exactly one PC selector
         * (--trace-pc or --trace-range). A selector with neither attachment, an attachment with no
         * selector, and two selectors are all refused; --watch-word stands alone. */
        const unsigned selectors = seen & (512U | 8192U);
        const unsigned attachments = seen & (1024U | 16384U);
        if ((selectors & (selectors - 1U)) != 0U) return probe_refused_token("arguments");
        if ((selectors == 0U) != (attachments == 0U)) return probe_refused_token("arguments");
        if ((seen & 4096U) != 0U && selectors == 0U) return probe_refused_token("arguments");
        probe.trace_set = selectors != 0U;
        probe.trace_range_set = (seen & 8192U) != 0U;
        probe.watch_set = (seen & 2048U) != 0U;
        probe.trace_word_set = (seen & 1024U) != 0U;
        probe.g1_set = (seen & 16384U) != 0U;
        probe.budget = budget;
        if (probe.trace_events && (!probe.g1_set || !probe.trace_last ||
            probe.budget != 1U || probe.repeat != 1U)) return probe_refused_token("arguments");
        return run_probe(path, base, sector_size, &probe);
    }
#endif
    const unsigned sources = seen & 13U;
    if (sources == 0U || (sources & (sources - 1U)) != 0U || ((seen & 16U) != 0U && (seen & 1U) != 0U)) {
        fputs("usage: dreamblast-disc-boot (--disc PATH | --iso PATH --base-lba N | --raw PATH --base-lba N) [--budget N]\n", stderr);
        return refused("arguments", DBDISC_ARGUMENTS);
    }
    if ((sources & 12U) != 0U && (seen & 16U) == 0U) return refused("arguments", DBDISC_BASE_LBA_MISSING);
    dbdisc_image image;
    dbdisc_reason reason = DBDISC_NONE;
    const dbdisc_status opened = sector_size == 0U ? dbdisc_open(path, &image, &reason)
                                                  : dbdisc_open_image(path, base, sector_size, &image, &reason);
    if (opened == DBDISC_REFUSED) return refused("open", reason);
    if (opened != DBDISC_OK) return harness("open");
    int code = 5;
    db_machine *machine = NULL;
    if (db_create(DB_DISC_PROFILE_ID, &machine) != DB_OK) { dbdisc_close(&image); return harness("create"); }
    dbdisc_boot_info info;
    memset(&info, 0, sizeof(info));
    static read_log log;
    log.image = &image;
    log.count = 0U;
    log.success = 0U;
    log.ipbin = 0U;
    const dbdisc_status booted = dbdisc_attach(&image, machine, logging_read, &log, &info);
    if (booted == DBDISC_REFUSED) code = refused("boot", info.reason);
    else if (booted != DBDISC_OK) code = harness("attach");
    else {
        db_run_result result;
        db_snapshot snapshot;
        if (db_run(machine, budget, &result) != DB_OK || db_inspect(machine, &snapshot) != DB_OK) code = harness("run");
        else if (result.stop != DB_STOP_PROGRAM_RETURN) {
            head("guest-stop", "run");
            printf(",\"stop\":%d,\"stop_name\":\"%s\",\"retired\":%" PRIu32 ",\"fault_address\":%" PRIu32
                   ",\"opcode\":%u,\"pc\":%" PRIu32 ",\"r4\":%" PRIu32 ",\"r5\":%" PRIu32 ",\"r6\":%" PRIu32
                   ",\"r7\":%" PRIu32,
                   (int)result.stop, STOP_NAMES[result.stop], result.retired, result.fault_address, (unsigned)result.opcode,
                   result.pc, snapshot.gpr[4], snapshot.gpr[5], snapshot.gpr[6], snapshot.gpr[7]);
            serial_json(machine);
            puts("}");
            code = 4;
        } else {
            head("returned", "run");
            printf(",\"stop\":%d,\"retired\":%" PRIu64, (int)result.stop, result.cumulative_retired);
            serial_json(machine);
            printf(",\"read_count\":%" PRIu32 ",\"reads\":[", log.count);
            for (uint32_t i = 0U; i < log.count && i < READ_LOG_MAX; ++i)
                printf("%s{\"lba\":%" PRIu32 ",\"form\":%" PRIu32 ",\"status\":%" PRIu32 "}", i == 0U ? "" : ",",
                       log.entry[i].lba, log.entry[i].form, log.entry[i].status);
            puts("]}");
            code = 0;
        }
    }
    db_destroy(machine);
    dbdisc_close(&image);
    return code;
}
