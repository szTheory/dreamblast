#include "db_internal.h"
#include <string.h>

/* The polled SPI packet task file. Register placement is corroborated by the
 * Linux Dreamcast GD-ROM driver; packet layouts are described in SPI 1.30.
 * The retired-instruction delay and unsupported-path behavior are local choices. */
#define G1_BASE UINT32_C(0xA05F7000)
#define G1_FAD_OFFSET 150U
#define G1_HIGH_AREA 45000U
#define G1_DELAY 8U

enum g1_register {
    G1_ALT = 0x18, G1_DATA = 0x80, G1_ERROR = 0x84, G1_REASON = 0x88,
    G1_SECTOR = 0x8C, G1_COUNT_LO = 0x90, G1_COUNT_HI = 0x94,
    G1_SELECT = 0x98, G1_STATUS = 0x9C
};
enum g1_phase { G1_IDLE, G1_PACKET, G1_BUSY, G1_DATA_IN, G1_DATA_OUT, G1_FAILED };
enum g1_packet {
    G1_TEST_UNIT = 0x00, G1_REQ_STAT = 0x10, G1_REQ_MODE = 0x11,
    G1_SET_MODE = 0x12, G1_REQ_ERROR = 0x13, G1_GET_TOC = 0x14,
    G1_REQ_SES = 0x15, G1_CD_OPEN = 0x16, G1_CD_PLAY = 0x20,
    G1_CD_SEEK = 0x21, G1_CD_SCAN = 0x22, G1_CD_READ = 0x30,
    G1_CD_READ2 = 0x31, G1_GET_SCD = 0x40, G1_SYS_CHK_SECU = 0x70,
    G1_SYS_REQ_SECU = 0x71, G1_AUTH = 0x72, G1_COMMAND_LIST = 0x73
};

/* ATA commands accepted at G1_STATUS (SPI 1.30 Table 3.3). 0x08 Soft Reset is handled before the
 * task-file write switch so it applies the post-reset values; the rest complete here. */
#define G1_CMD_DIAGNOSTIC 0x90U
#define G1_CMD_PACKET 0xA0U
#define G1_CMD_IDENTIFY 0xA1U
#define G1_CMD_SET_FEATURES 0xEFU
#define G1_SET_FEATURES_TRANSFER 0x13U /* feature 3: transfer mode */
#define G1_SET_FEATURES_MWDMA2 0x22U   /* upper 5 bits Multi Word DMA, lower 3 bits mode 2 */
#define G1_IDENTIFY_BYTES 80U

/* The G1 security checksum: a byte-wise 16-bit accumulator with the sticky 0x1104 fold. Only a
 * guest data read of the BIOS feeds it; the compare runs after (EADR - 1) bytes against the
 * little-endian trailer at ROM offset 0x1FFFFE. State 0 is in progress, 2 failed, 3 passed; 1
 * stays unassigned. A non-sequential address is recorded by the assumption below, not acted on. */
#define G1_SECUR_COMPARE UINT32_C(0x1ffffe)
#define G1_SECUR_FOLD UINT32_C(0x1104)

/* Morton bit spread: bit m to bit 2m, so 0xFF reads 0x5555 and 0x52 reads 0x1104. */
static uint32_t spread_byte(uint32_t byte) {
    uint32_t spread = 0U;
    for (unsigned bit = 0U; bit < 8U; ++bit)
        if ((byte & (UINT32_C(1) << bit)) != 0U) spread |= UINT32_C(1) << (2U * bit);
    return spread;
}

void db_gd_security_arm(db_machine *machine, uint32_t eadr) {
    db_gd_state *gd = &machine->gd;
    if (gd->sec_failed != 0U) return; /* a mismatch is sticky: a corrupt BIOS cannot re-arm the window open */
    gd->sec_armed = 1U;
    gd->sec_state = 0U;
    gd->sec_accum = 0U;
    gd->sec_fold = 0U;
    gd->sec_eadr = eadr;
    gd->sec_bytes = 0U;
    gd->sec_expected = 0U;
}

void db_gd_security_feed(db_machine *machine, uint32_t address, unsigned width, uint32_t value) {
    db_gd_state *gd = &machine->gd;
    (void)address; /* The model assumes the retail in-order uncached read; a non-sequential read is not acted on. */
    if (gd->sec_armed == 0U || gd->sec_state != 0U) return;
    const uint32_t end = gd->sec_eadr - 1U;
    for (unsigned i = 0U; i < width && gd->sec_bytes < end; ++i, ++gd->sec_bytes) {
        gd->sec_accum += spread_byte((value >> (8U * i)) & UINT32_C(0xff)) ^ gd->sec_fold;
        if (gd->sec_accum > UINT32_C(0xffff)) {
            gd->sec_accum &= UINT32_C(0xffff);
            gd->sec_fold ^= G1_SECUR_FOLD;
        }
    }
    if (gd->sec_bytes == end) {
        gd->sec_expected = (uint32_t)machine->bios[G1_SECUR_COMPARE] |
            ((uint32_t)machine->bios[G1_SECUR_COMPARE + 1U] << 8U);
        gd->sec_state = gd->sec_accum == gd->sec_expected ? 3U : 2U;
        if (gd->sec_state == 2U) {
            gd->sec_failed = 1U;
            memset(&machine->gd.dma, 0, sizeof(machine->gd.dma)); /* a queued transfer cannot survive the failure */
        }
    }
}

uint32_t db_gd_security_state(const db_machine *machine) {
    return machine->gd.sec_state;
}

/* The boot profile's ATA window stays open while the checksum is unarmed or in progress, and closes
 * for good once it has completed a mismatch. The host decides whether to arm; the probe always does. */
int db_gd_security_blocked(const db_machine *machine) {
    return machine->boot != 0U && machine->gd.sec_failed != 0U;
}

int db_gd_drive_register(uint32_t address, unsigned width) {
    switch (address - G1_BASE) {
    case G1_DATA: return width == 2U;
    case G1_ALT: case G1_ERROR: case G1_REASON: case G1_SECTOR:
    case G1_COUNT_LO: case G1_COUNT_HI: case G1_SELECT: case G1_STATUS:
        /* The GD-ROM block is a 1/2-byte window: a 16-bit access carries the register byte in the low lane. */
        return width == 1U || width == 2U;
    default: return 0;
    }
}

static uint32_t track_end(const db_disc_track *track) {
    /* Validated at attach, including room for the FAD offset. */
    return track->start_lba + track->sector_count;
}

static uint8_t track_flags(const db_disc_track *track) {
    return track->data != 0U ? 0x41U : 0x01U;
}

static uint8_t media_status(const db_machine *machine) {
    return machine->gd.read != NULL ? 2U : 7U;
}

void db_gd_drive_reset(db_machine *machine) {
    db_gd_drive *drive = &machine->gd.drive;
    memset(drive, 0, sizeof(*drive));
    memset(&machine->gd.dma, 0, sizeof(machine->gd.dma));
    drive->mode[5] = 0xB4U; /* Standby time in seconds, big endian. */
    drive->mode[6] = 0x19U;
    drive->mode[9] = 8U;
    drive->sector = machine->gd.read != NULL ? 0x82U : 7U;
    /* The ATA post-reset task file (SPI 1.30 §3.3.1.1): the drive reports these values once BSY
     * clears. The SPI media status stays in `sector` and is never overwritten by an ATA phase. */
    drive->ata_error = 0x01U;
    drive->cyl_lo = 0x14U;
    drive->cyl_hi = 0xEBU;
    drive->ata_count = 0x01U;
    drive->ata_sector = 0x01U;
    if (machine->gd.read != NULL)
        drive->head_fad = machine->gd.layout.tracks[0].start_lba + G1_FAD_OFFSET;
}

static void fail_packet(db_gd_drive *drive, uint8_t key, uint8_t asc) {
    drive->sense = key;
    drive->asc = asc;
    drive->ascq = 0U;
    drive->phase = G1_FAILED;
}

static void set_chunk(db_gd_drive *drive) {
    const uint32_t remaining = drive->length - drive->position;
    /* A host byte limit of zero permits the whole response. Word transfers
     * round an odd host limit down, with one word as the minimum. */
    const uint32_t limit = drive->byte_count & ~1U;
    const uint32_t maximum = drive->byte_count == 0U ? remaining : (limit == 0U ? 2U : limit);
    drive->chunk_end = drive->position + (remaining < maximum ? remaining : maximum);
}

static void prepare_data(db_gd_drive *drive, uint32_t length, enum g1_phase phase) {
    drive->position = 0U;
    drive->length = length;
    if (length == 0U) {
        drive->phase = G1_IDLE;
        return;
    }
    drive->phase = (uint8_t)phase;
    set_chunk(drive);
}

/* The 80-byte SPI Table 3.5 identify layout. The maker, model and firmware bytes are project-authored
 * placeholders declared here, not copied hardware dump strings. */
static void identify_reply(db_gd_drive *drive) {
    memset(drive->data, 0, G1_IDENTIFY_BYTES);
    memcpy(drive->data + 0x10U, "DREAMBLAST", 10U);
    memcpy(drive->data + 0x20U, "VIRTUAL GD-ROM", 14U);
    memcpy(drive->data + 0x30U, "DB-0.1", 6U);
    prepare_data(drive, G1_IDENTIFY_BYTES, G1_DATA_IN);
}

#define G1_SECURITY_BYTES 43U
#define G1_SCD_BYTES 5U

/* The fixed 0x71 reply: a project-authored 43-byte "valid GD-ROM" block beginning 0x1F with zero-filled
 * project ID fields, obfuscated with the inverse of the documented extraction rule (advance one, read
 * a skip byte, skip = byte - 2, advance skip, copy the next byte). The skip sequence is deterministic.
 * No hardware dump blob or Sega string is copied. The reply does not unlock ATA; only the G1 checksum
 * state does. */
static void security_reply(db_gd_drive *drive) {
    uint8_t payload[G1_SECURITY_BYTES];
    memset(payload, 0, sizeof(payload));
    payload[0] = 0x1FU;
    uint32_t at = 0U;
    for (uint32_t i = 0U; i < G1_SECURITY_BYTES; ++i) {
        const uint32_t skip = (i * 7U) % 5U;
        drive->data[at++] = 0U;                   /* the byte the extraction advances over */
        drive->data[at++] = (uint8_t)(skip + 2U); /* the skip byte: skip = value - 2 */
        for (uint32_t k = 0U; k < skip; ++k) drive->data[at++] = 0U;
        drive->data[at++] = payload[i];
    }
    prepare_data(drive, at, G1_DATA_IN);
}

/* A declared fixed subcode status block for 0x40 GET_SCD; project-authored, not a hardware claim. */
static void subcode_status(db_gd_drive *drive) {
    memset(drive->data, 0, G1_SCD_BYTES);
    drive->data[2] = 0x01U;
    prepare_data(drive, G1_SCD_BYTES, G1_DATA_IN);
}

static int media_present(db_machine *machine) {
    if (machine->gd.read != NULL) return 1;
    fail_packet(&machine->gd.drive, 2U, 0x3AU);
    return 0;
}

static void put_be24(uint8_t *bytes, uint32_t value) {
    bytes[0] = (uint8_t)(value >> 16U);
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)value;
}

static uint32_t get_be24(const uint8_t *bytes) {
    return ((uint32_t)bytes[0] << 16U) | ((uint32_t)bytes[1] << 8U) | bytes[2];
}

static void small_reply(db_gd_drive *drive, uint32_t length, uint32_t offset, uint32_t count) {
    if ((offset & 1U) != 0U || offset > length) {
        fail_packet(drive, 5U, 0x24U);
        return;
    }
    if (count > length - offset) count = length - offset;
    memmove(drive->data, drive->data + offset, count);
    prepare_data(drive, count, G1_DATA_IN);
}

static void request_status(db_machine *machine) {
    db_gd_drive *drive = &machine->gd.drive;
    memset(drive->data, 0, 10U);
    drive->data[0] = media_status(machine);
    drive->data[8] = drive->mode[9];
    if (machine->gd.read != NULL) {
        const db_disc_track *track = db_gd_find_track(&machine->gd.layout, drive->head_fad - G1_FAD_OFFSET);
        drive->data[1] = 0x80U;
        if (track != NULL) {
            drive->data[2] = track_flags(track);
            drive->data[3] = (uint8_t)track->number;
            drive->data[4] = 1U;
        }
        put_be24(drive->data + 5U, drive->head_fad);
    }
    small_reply(drive, 10U, drive->packet[2], drive->packet[4]);
}

static void request_error(db_gd_drive *drive) {
    memset(drive->data, 0, 10U);
    drive->data[0] = 0xF0U;
    drive->data[2] = drive->sense;
    drive->data[8] = drive->asc;
    drive->data[9] = drive->ascq;
    drive->sense = drive->asc = drive->ascq = 0U;
    small_reply(drive, 10U, 0U, drive->packet[4]);
}

static void track_summary(uint8_t *output, const db_disc_track *track) {
    output[0] = track_flags(track);
    output[1] = (uint8_t)track->number;
    output[2] = output[3] = 0U;
}

static void get_toc(db_machine *machine) {
    db_gd_drive *drive = &machine->gd.drive;
    if (!media_present(machine)) return;
    if (drive->packet[1] > 1U) {
        fail_packet(drive, 5U, 0x24U);
        return;
    }
    const db_disc_layout *layout = &machine->gd.layout;
    const db_disc_track *first = NULL, *last = NULL;
    memset(drive->data, 0xFF, 408U);
    for (uint32_t i = 0U; i < layout->track_count; ++i) {
        const db_disc_track *track = &layout->tracks[i];
        if ((track->start_lba >= G1_HIGH_AREA) != (drive->packet[1] != 0U)) continue;
        if (first == NULL) first = track;
        last = track;
        uint8_t *entry = drive->data + (track->number - 1U) * 4U;
        entry[0] = track_flags(track);
        put_be24(entry + 1U, track->start_lba + G1_FAD_OFFSET);
    }
    if (first != NULL && last != NULL) {
        track_summary(drive->data + 396U, first);
        track_summary(drive->data + 400U, last);
        drive->data[404] = track_flags(last);
        put_be24(drive->data + 405U, track_end(last) + G1_FAD_OFFSET);
    }
    small_reply(drive, 408U, 0U, ((uint32_t)drive->packet[3] << 8U) | drive->packet[4]);
}

static void request_session(db_machine *machine) {
    db_gd_drive *drive = &machine->gd.drive;
    if (!media_present(machine)) return;
    const db_disc_layout *layout = &machine->gd.layout;
    const db_disc_track *sessions[2] = {&layout->tracks[0], NULL};
    unsigned count = 1U;
    for (uint32_t i = 1U; i < layout->track_count; ++i) {
        if (sessions[0]->start_lba < G1_HIGH_AREA && layout->tracks[i].start_lba >= G1_HIGH_AREA) {
            sessions[count++] = &layout->tracks[i];
            break;
        }
    }
    const unsigned session = drive->packet[2];
    if (session > count) {
        fail_packet(drive, 5U, 0x24U);
        return;
    }
    drive->data[0] = media_status(machine);
    drive->data[1] = 0U;
    if (session == 0U) {
        drive->data[2] = (uint8_t)count;
        put_be24(drive->data + 3U, track_end(&layout->tracks[layout->track_count - 1U]) + G1_FAD_OFFSET);
    } else {
        const db_disc_track *track = sessions[session - 1U];
        drive->data[2] = (uint8_t)track->number;
        put_be24(drive->data + 3U, track->start_lba + G1_FAD_OFFSET);
    }
    small_reply(drive, 6U, 0U, drive->packet[4]);
}

static void sector_failure(db_gd_drive *drive, db_sector_status status) {
    switch (status) {
    case DB_SECTOR_OUT_OF_RANGE: fail_packet(drive, 5U, 0x21U); break;
    case DB_SECTOR_NOT_DATA: fail_packet(drive, 5U, 0x64U); break;
    case DB_SECTOR_NO_RAW: fail_packet(drive, 5U, 0x24U); break;
    default: fail_packet(drive, 3U, 0x11U); break;
    }
}

static void db_gd_dma_transfer(db_machine *machine);

static void read_sectors(db_machine *machine) {
    db_gd_state *gd = &machine->gd;
    db_gd_drive *drive = &gd->drive;
    if (!media_present(machine)) return;
    const uint8_t flags = drive->packet[1];
    const uint32_t fad = get_be24(drive->packet + 2U);
    const uint32_t count = get_be24(drive->packet + 8U);
    const int dma = gd->dma.active != 0U && gd->dma.direction != 0U;
    if (flags != 0x20U && flags != 0x24U && flags != 0x10U && flags != 0x14U) {
        fail_packet(drive, 5U, 0x24U);
        return;
    }
    /* The 16-sector cap belongs to the PIO scratch buffer only; a DMA transfer streams from the
     * reader and is bounded by SB_GDLEN and the destination span at start time. */
    if (fad < G1_FAD_OFFSET || count == 0U ||
        (!dma && count > sizeof(drive->data) / DB_SECTOR_RAW_BYTES)) {
        fail_packet(drive, 5U, 0x21U);
        return;
    }
    const uint32_t lba = fad - G1_FAD_OFFSET;
    const db_disc_track *track = db_gd_find_track(&gd->layout, lba);
    if (track == NULL || count > track_end(track) - lba) {
        fail_packet(drive, 5U, 0x21U);
        return;
    }
    if (track->data == 0U) {
        fail_packet(drive, 5U, 0x64U);
        return;
    }
    const int raw = (flags & 0x10U) != 0U;
    const db_sector_form form = raw ? DB_SECTOR_RAW_2352 : DB_SECTOR_USER_2048;
    const uint32_t size = raw ? DB_SECTOR_RAW_BYTES : DB_SECTOR_USER_BYTES;
    if (dma) {
        /* Defer the movement: SB_GDST streams it sector by sector into guest RAM. */
        gd->dma.pending = 1U;
        gd->dma.fad = fad;
        gd->dma.count = count;
        gd->dma.form = (uint32_t)form;
        drive->head_fad = fad + count - 1U;
        drive->phase = G1_IDLE;
        if (gd->dma.start_requested != 0U) db_gd_dma_transfer(machine);
        return;
    }
    for (uint32_t i = 0U; i < count; ++i) {
        const db_sector_status status = db_gd_read_sector(machine, lba + i, form, drive->data + i * size, size);
        if (status != DB_SECTOR_OK) {
            sector_failure(drive, status);
            return;
        }
    }
    drive->head_fad = fad + count - 1U;
    prepare_data(drive, count * size, G1_DATA_IN);
}

/* GD-DMA: a start validates the destination through the boot resolver and the SB_GDAPRO range before
 * the first byte, streams from db_gd_read_sector, and latches ISTNRM bit 14 or ISTERR bit 12/13.
 * Plan 02 latches those status bits; plan 03 makes them deliverable through the boot INTC window,
 * the per-bank masks and the level, and calls holly_refresh so a set, unmasked bit wakes the loop. */
static void dma_error(db_machine *machine, unsigned bit) {
    machine->holly.ist_err |= UINT32_C(1) << bit;
    db_gd_dma *dma = &machine->gd.dma;
    dma->active = 0U;
    dma->busy = 0U;
    dma->pending = 0U;
    dma->start_requested = 0U;
    dma->completed = dma->current = 0U; /* SB_GDLEND/SB_GDSTARD report this transfer, not a stale one */
    holly_refresh(machine);
}

/* SB_GDAPRO: the 0x8843 code in bits 31-16 and two 7-bit A26-A20 bounds in bits 14-8 and 6-0. The
 * field order is a recorded ambiguity; a span is in range when every 1 MiB index it touches lies
 * between the two bounds. Zero means not programmed, so no range check applies. */
static int apro_covers(uint32_t apro, uint32_t start, uint32_t length) {
    if (apro == 0U) return 1;
    if ((apro >> 16U) != UINT32_C(0x8843)) return 0;
    const uint32_t a = (apro >> 8U) & UINT32_C(0x7f), b = apro & UINT32_C(0x7f);
    const uint32_t low = a < b ? a : b, high = a < b ? b : a;
    const uint32_t first = (start >> 20U) & UINT32_C(0x7f);
    const uint32_t last = ((start + length - 1U) >> 20U) & UINT32_C(0x7f);
    return first >= low && last <= high;
}

static void db_gd_dma_transfer(db_machine *machine) {
    db_gd_dma *dma = &machine->gd.dma;
    if (db_gd_security_blocked(machine)) {
        dma->pending = 0U;
        dma->start_requested = 0U;
        return;
    }
    if (dma->pending == 0U) return;
    if (dma->active == 0U || dma->direction == 0U) {
        dma_error(machine, 12U);
        return;
    }
    const uint32_t size = dma->form == (uint32_t)DB_SECTOR_RAW_2352 ? DB_SECTOR_RAW_BYTES : DB_SECTOR_USER_BYTES;
    /* SB_GDLEN is a byte count with a 32-byte transfer unit and 0 meaning 32 MiB, not a unit count. */
    const uint64_t data = (uint64_t)dma->count * size;
    uint64_t length = dma->length == 0U ? data : (dma->length < data ? dma->length : data);
    length = (length + 31U) & ~UINT64_C(31); /* a non-multiple of 32 is padded with zeroes */
    uint32_t encoded = 0U;
    const db_memory_kind kind = boot_resolve(machine, dma->start, (size_t)length, &encoded);
    const int in_ram = kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW(encoded) == DB_BOOT_WINDOW_RAM;
    if (!in_ram || !apro_covers(dma->apro, dma->start, (uint32_t)length)) {
        dma_error(machine, in_ram ? 13U : 12U);
        return;
    }
    const uint32_t total = (uint32_t)length;
    uint8_t *destination = machine->scene_ram + DB_BOOT_OFFSET(encoded);
    ++machine->counters.dma_starts;
    dma->busy = 1U;
    uint32_t written = 0U;
    for (uint32_t i = 0U; i < dma->count && written < total; ++i) {
        uint8_t sector[DB_SECTOR_RAW_BYTES];
        const db_sector_status status = db_gd_read_sector(machine, dma->fad - G1_FAD_OFFSET + i,
                                                          (db_sector_form)dma->form, sector, size);
        if (status != DB_SECTOR_OK) {
            dma_error(machine, 12U); /* a reader failure is a named error, never a crash */
            return;
        }
        const uint32_t take = total - written < size ? total - written : size;
        memcpy(destination + written, sector, take);
        written += take;
    }
    while (written < total) destination[written++] = 0U;
    dma->completed = total;
    dma->current = dma->start + total;
    dma->pending = 0U;
    dma->start_requested = 0U;
    dma->busy = 0U;
    ++machine->counters.dma_completions;
    machine->holly.ist |= UINT32_C(0x4000);
    holly_refresh(machine);
}

uint32_t db_gd_dma_read(const db_machine *machine, int index) {
    const db_gd_dma *dma = &machine->gd.dma;
    switch (index) {
    case DB_GD_DMA_STAR: return dma->start;
    case DB_GD_DMA_LEN: return dma->length;
    case DB_GD_DMA_DIR: return dma->direction;
    case DB_GD_DMA_EN: return dma->active;
    case DB_GD_DMA_ST: return dma->busy;
    case DB_GD_DMA_STARD: return dma->current;
    case DB_GD_DMA_LEND: return dma->completed;
    default: return 0U; /* SB_GDAPRO and SB_G1GDRC are write-only */
    }
}

void db_gd_dma_write(db_machine *machine, int index, uint32_t value) {
    db_gd_dma *dma = &machine->gd.dma;
    if (db_gd_security_blocked(machine)) return; /* a mismatch closes the DMA window with the task file */
    switch (index) {
    case DB_GD_DMA_STAR: dma->start = value & UINT32_C(0x1fffffe0); break;
    case DB_GD_DMA_LEN: dma->length = value & UINT32_C(0x01ffffe0); break;
    case DB_GD_DMA_DIR: dma->direction = value & 1U; break;
    case DB_GD_DMA_EN:
        dma->active = value & 1U;
        if (dma->active == 0U) {
            dma->busy = 0U;
            dma->pending = 0U;
            dma->start_requested = 0U;
        }
        break;
    case DB_GD_DMA_ST:
        if ((value & 1U) == 0U) break; /* write 0 is ignored */
        dma->start_requested = 1U;
        db_gd_dma_transfer(machine);
        break;
    case DB_GD_DMA_APRO: dma->apro = value; break;
    case DB_GD_DMA_GDRC: dma->gdrc = value; break;
    default: break; /* SB_GDSTARD and SB_GDLEND are read-only */
    }
}

void db_gd_drive_tick(db_machine *machine) {
    db_gd_drive *drive = &machine->gd.drive;
    drive->deadline = 0U;
    switch (drive->packet[0]) {
    case G1_TEST_UNIT:
        drive->phase = G1_IDLE;
        break;
    case G1_REQ_STAT: request_status(machine); break;
    case G1_REQ_MODE:
        memset(drive->data, ' ', 32U);
        memcpy(drive->data, drive->mode, sizeof(drive->mode));
        if (machine->boot != 0U) { /* drive identifier at 10, revision at 18; the retail BIOS checks the latter */
            memcpy(drive->data + 10U, "SE      ", 8U);
            memcpy(drive->data + 18U, "Rev 6.42", 8U);
        }
        small_reply(drive, 32U, drive->packet[2], drive->packet[4]);
        break;
    case G1_SET_MODE: {
        const unsigned offset = drive->packet[2], count = drive->packet[4];
        if ((offset & 1U) != 0U || offset > sizeof(drive->mode) || count > sizeof(drive->mode) - offset)
            fail_packet(drive, 5U, 0x24U);
        else
            prepare_data(drive, count, G1_DATA_OUT);
        break;
    }
    case G1_REQ_ERROR: request_error(drive); break;
    case G1_GET_TOC: get_toc(machine); break;
    case G1_REQ_SES: request_session(machine); break;
    /* Accepted-and-recorded boot-set packets: status GOOD with a declared no-data reply, so the BIOS
     * driver does not fail or stall on them. Their hardware replies are unestablished. */
    case G1_CD_OPEN: case G1_CD_PLAY: case G1_CD_SEEK: case G1_CD_SCAN:
        drive->phase = G1_IDLE;
        break;
    case G1_CD_READ: case G1_CD_READ2: read_sectors(machine); break;
    case G1_GET_SCD: subcode_status(drive); break;
    case G1_SYS_CHK_SECU:
        if (drive->packet[1] != 0x1FU && drive->packet[1] != 0x9FU) fail_packet(drive, 5U, 0x24U);
        else drive->phase = G1_IDLE;
        break;
    case G1_SYS_REQ_SECU: security_reply(drive); break;
    case G1_AUTH: case G1_COMMAND_LIST: drive->phase = G1_IDLE; break;
    default: fail_packet(drive, 5U, 0x20U); break;
    }
    /* The command completed or failed: latch ISTEXT bit 0; the guest's next status read clears it. */
    machine->holly.ist_ext |= UINT32_C(1);
    holly_refresh(machine);
}

static uint32_t status_byte(const db_gd_drive *drive) {
    if (drive->phase == G1_BUSY || (drive->control & 4U) != 0U) return 0xD0U;
    if (drive->phase == G1_FAILED) return 0x51U;
    if (drive->phase == G1_IDLE) return 0x50U;
    return 0x58U;
}

static void advance_data(db_machine *machine) {
    db_gd_drive *drive = &machine->gd.drive;
    if (drive->position < drive->chunk_end) return;
    if (drive->position != drive->length) {
        set_chunk(drive);
        return;
    }
    if (drive->phase == G1_DATA_OUT)
        memcpy(drive->mode + drive->packet[2], drive->data, drive->length);
    /* A boot data-in transfer completes a second time, after its last word. */
    const int completed = machine->boot != 0U && drive->phase == G1_DATA_IN;
    drive->phase = G1_IDLE;
    if (completed) {
        machine->holly.ist_ext |= UINT32_C(1);
        holly_refresh(machine);
    }
}

uint32_t db_gd_drive_read(db_machine *machine, uint32_t address) {
    db_gd_drive *drive = &machine->gd.drive;
    /* The retail BIOS arms the checksum at the G1 bus reset and then brings the drive up, so the
     * ATA window cannot be closed until the checksum passes: the gate closes only on a completed
     * mismatch, which keeps a corrupt BIOS off the disc. */
    if (db_gd_security_blocked(machine)) return UINT32_MAX;
    /* The ATA status register (G1_STATUS, 0x1F7) is the drive-side source clear for ISTEXT bit 0, so
     * a serviced interrupt does not re-assert. The alternate status register (G1_ALT, 0x3F6) is a
     * read-only shadow that must NOT clear the interrupt (ATA-4 §7.7): the retail BIOS polls G1_ALT
     * for BSY/DRQ and then reads the completion flag, so clearing it here loses the command
     * completion and the poll never clears. */
    if (machine->boot != 0U && address - G1_BASE == G1_STATUS) {
        machine->holly.ist_ext &= ~UINT32_C(1);
        holly_refresh(machine);
    }
    ++machine->counters.g1_reads;
    const int transferring = drive->phase == G1_DATA_IN || drive->phase == G1_DATA_OUT;
    const uint32_t count = transferring ? drive->chunk_end - drive->position : drive->byte_count;
    switch (address - G1_BASE) {
    case G1_ALT: case G1_STATUS: return status_byte(drive);
    case G1_ERROR:
        return drive->phase != G1_FAILED ? drive->ata_error :
            ((uint32_t)drive->sense << 4U) | (drive->sense == 5U ? 4U : 0U);
    case G1_REASON:
        if (drive->phase == G1_PACKET) return 1U;
        if (drive->phase == G1_DATA_IN) return 2U;
        if (drive->phase == G1_DATA_OUT) return 0U;
        return drive->phase == G1_FAILED ? 3U : drive->ata_count;
    case G1_SECTOR: return drive->phase == G1_IDLE ? drive->ata_sector : drive->sector;
    case G1_SELECT: return drive->select;
    /* Outside an SPI packet the shared registers carry the ATA cylinder low/high post-reset values;
     * the SPI host byte count is what they carry while a packet is active. */
    case G1_COUNT_LO: return drive->phase == G1_IDLE ? drive->cyl_lo : count & 0xFFU;
    case G1_COUNT_HI: return drive->phase == G1_IDLE ? drive->cyl_hi : count >> 8U;
    case G1_DATA: {
        if (drive->phase != G1_DATA_IN) return 0xFFFFU;
        uint32_t word = drive->data[drive->position++];
        if (drive->position < drive->chunk_end) word |= (uint32_t)drive->data[drive->position++] << 8U;
        advance_data(machine);
        return word;
    }
    default: return 0U;
    }
}

static void write_data(db_machine *machine, uint32_t value) {
    db_gd_drive *drive = &machine->gd.drive;
    if (drive->phase == G1_PACKET) {
        drive->packet[drive->packet_size++] = (uint8_t)value;
        drive->packet[drive->packet_size++] = (uint8_t)(value >> 8U);
        if (drive->packet_size == sizeof(drive->packet)) {
            drive->phase = G1_BUSY;
            const uint64_t now = machine->state.retired;
            drive->deadline = now > UINT64_MAX - G1_DELAY ? UINT64_MAX : now + G1_DELAY;
        }
    } else if (drive->phase == G1_DATA_OUT) {
        drive->data[drive->position++] = (uint8_t)value;
        if (drive->position < drive->chunk_end) drive->data[drive->position++] = (uint8_t)(value >> 8U);
        advance_data(machine);
    }
}

void db_gd_drive_write(db_machine *machine, uint32_t address, uint32_t value) {
    db_gd_drive *drive = &machine->gd.drive;
    if (db_gd_security_blocked(machine)) return;
    ++machine->counters.g1_commands;
    const uint32_t reg = address - G1_BASE;
    if (reg == G1_ALT) {
        if ((value & 4U) != 0U) db_gd_drive_reset(machine);
        drive->control = (uint8_t)value;
        return;
    }
    if ((drive->control & 4U) != 0U) return;
    if (reg == G1_STATUS && value == 8U) {
        db_gd_drive_reset(machine);
        return;
    }
    if (reg == G1_DATA) {
        write_data(machine, value);
        return;
    }
    if (drive->phase != G1_IDLE && drive->phase != G1_FAILED) return;
    switch (reg) {
    case G1_ERROR: drive->features = (uint8_t)value; break;
    case G1_REASON: drive->ata_count = (uint8_t)value; break;
    case G1_SECTOR: drive->ata_sector = (uint8_t)value; break;
    case G1_SELECT: drive->select = (uint8_t)value; break;
    case G1_COUNT_LO: drive->byte_count = (uint16_t)((drive->byte_count & 0xFF00U) | (uint8_t)value); break;
    case G1_COUNT_HI: drive->byte_count = (uint16_t)((drive->byte_count & 0x00FFU) | ((uint32_t)(uint8_t)value << 8U)); break;
    case G1_STATUS:
        switch ((uint8_t)value) {
        case G1_CMD_PACKET:
            if ((drive->features & 1U) != 0U || (drive->select & 0x10U) != 0U) fail_packet(drive, 5U, 0x24U);
            else {
                drive->phase = G1_PACKET;
                drive->packet_size = 0U;
            }
            break;
        case G1_CMD_DIAGNOSTIC:
            drive->ata_error = 0x01U; /* normal */
            drive->phase = G1_IDLE;
            break;
        case G1_CMD_IDENTIFY:
            identify_reply(drive);
            break;
        case G1_CMD_SET_FEATURES:
            if (drive->features == G1_SET_FEATURES_TRANSFER && drive->ata_count == G1_SET_FEATURES_MWDMA2) {
                drive->features = 0U; /* the transfer mode is declared but not separately modeled */
                drive->ata_error = 0x01U;
                drive->phase = G1_IDLE;
            } else {
                fail_packet(drive, 5U, 0x24U);
            }
            break;
        default: fail_packet(drive, 5U, 0x20U); break;
        }
        break;
    default: break;
    }
}

/* Probe-only observation of the G1 drive's received packet and presented status. The public header
 * is at its Core stop, so the probe driver and the test declare these accessors themselves; the GD
 * unit owns the drive state and changes nothing. db_read_memory has no DB_MEMORY_G1 branch and would
 * return VRAM bytes, so the task file is observed only through here. */
uint32_t db_gd_probe_packet_size(const db_machine *machine) {
    return machine->gd.drive.packet_size;
}

uint32_t db_gd_probe_packet_word(const db_machine *machine, unsigned index) {
    return index < sizeof machine->gd.drive.packet ? machine->gd.drive.packet[index] : UINT32_MAX;
}

uint32_t db_gd_probe_phase(const db_machine *machine) {
    return machine->gd.drive.phase;
}

uint32_t db_gd_probe_status(const db_machine *machine) {
    return status_byte(&machine->gd.drive);
}
