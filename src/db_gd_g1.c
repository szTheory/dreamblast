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
    G1_REQ_SES = 0x15, G1_CD_READ = 0x30
};

int db_gd_drive_register(uint32_t address, unsigned width) {
    switch (address - G1_BASE) {
    case G1_DATA: return width == 2U;
    case G1_ALT: case G1_ERROR: case G1_REASON: case G1_SECTOR:
    case G1_COUNT_LO: case G1_COUNT_HI: case G1_SELECT: case G1_STATUS:
        return width == 1U;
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
    drive->mode[5] = 0xB4U; /* Standby time in seconds, big endian. */
    drive->mode[6] = 0x19U;
    drive->mode[9] = 8U;
    drive->sector = machine->gd.read != NULL ? 0x82U : 7U;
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

static void read_sectors(db_machine *machine) {
    db_gd_state *gd = &machine->gd;
    db_gd_drive *drive = &gd->drive;
    if (!media_present(machine)) return;
    const uint8_t flags = drive->packet[1];
    const uint32_t fad = get_be24(drive->packet + 2U);
    const uint32_t count = get_be24(drive->packet + 8U);
    if (flags != 0x20U && flags != 0x24U && flags != 0x10U && flags != 0x14U) {
        fail_packet(drive, 5U, 0x24U);
        return;
    }
    if (fad < G1_FAD_OFFSET || count == 0U || count > sizeof(drive->data) / DB_SECTOR_RAW_BYTES) {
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
    case G1_CD_READ: read_sectors(machine); break;
    default: fail_packet(drive, 5U, 0x20U); break;
    }
}

static uint32_t status_byte(const db_gd_drive *drive) {
    if (drive->phase == G1_BUSY || (drive->control & 4U) != 0U) return 0xD0U;
    if (drive->phase == G1_FAILED) return 0x51U;
    if (drive->phase == G1_IDLE) return 0x50U;
    return 0x58U;
}

static void advance_data(db_gd_drive *drive) {
    if (drive->position < drive->chunk_end) return;
    if (drive->position != drive->length) {
        set_chunk(drive);
        return;
    }
    if (drive->phase == G1_DATA_OUT)
        memcpy(drive->mode + drive->packet[2], drive->data, drive->length);
    drive->phase = G1_IDLE;
}

uint32_t db_gd_drive_read(db_machine *machine, uint32_t address) {
    db_gd_drive *drive = &machine->gd.drive;
    const int transferring = drive->phase == G1_DATA_IN || drive->phase == G1_DATA_OUT;
    const uint32_t count = transferring ? drive->chunk_end - drive->position : drive->byte_count;
    switch (address - G1_BASE) {
    case G1_ALT: case G1_STATUS: return status_byte(drive);
    case G1_ERROR:
        return drive->phase != G1_FAILED ? 0U : ((uint32_t)drive->sense << 4U) | (drive->sense == 5U ? 4U : 0U);
    case G1_REASON:
        if (drive->phase == G1_PACKET) return 1U;
        if (drive->phase == G1_DATA_IN) return 2U;
        return drive->phase == G1_DATA_OUT ? 0U : 3U;
    case G1_SECTOR: return drive->sector;
    case G1_SELECT: return drive->select;
    case G1_COUNT_LO: return count & 0xFFU;
    case G1_COUNT_HI: return count >> 8U;
    case G1_DATA: {
        if (drive->phase != G1_DATA_IN) return 0xFFFFU;
        uint32_t word = drive->data[drive->position++];
        if (drive->position < drive->chunk_end) word |= (uint32_t)drive->data[drive->position++] << 8U;
        advance_data(drive);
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
        advance_data(drive);
    }
}

void db_gd_drive_write(db_machine *machine, uint32_t address, uint32_t value) {
    db_gd_drive *drive = &machine->gd.drive;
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
    case G1_SECTOR: drive->sector = (uint8_t)value; break;
    case G1_SELECT: drive->select = (uint8_t)value; break;
    case G1_COUNT_LO: drive->byte_count = (uint16_t)((drive->byte_count & 0xFF00U) | (uint8_t)value); break;
    case G1_COUNT_HI: drive->byte_count = (uint16_t)((drive->byte_count & 0x00FFU) | ((uint32_t)(uint8_t)value << 8U)); break;
    case G1_STATUS:
        if (value != 0xA0U) fail_packet(drive, 5U, 0x20U);
        else if ((drive->features & 1U) != 0U || (drive->select & 0x10U) != 0U) fail_packet(drive, 5U, 0x24U);
        else {
            drive->phase = G1_PACKET;
            drive->packet_size = 0U;
        }
        break;
    default: break;
    }
}
