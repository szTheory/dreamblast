#include "db_internal.h"
#include <string.h>

#define DB_GD_FAD_OFFSET 150U

/* The reader-attach call, the drive state it owns and the BIOS vector dispatch. */
static int layout_valid(const db_disc_layout *layout) {
    uint64_t end = 0U;
    uint32_t previous = 0U;
    if (layout->track_count == 0U || layout->track_count > DB_DISC_MAX_TRACKS) return 0;
    for (uint32_t i = 0U; i < layout->track_count; i++) {
        const db_disc_track *track = &layout->tracks[i];
        if (track->number < 1U || track->number > DB_DISC_MAX_TRACKS || track->number <= previous) return 0;
        if (track->data > 1U || (uint64_t)track->start_lba < end) return 0;
        end = (uint64_t)track->start_lba + track->sector_count;
        if (end + DB_GD_FAD_OFFSET > UINT64_C(0xFFFFFF)) return 0;
        previous = track->number;
    }
    return 1;
}

/* The six BIOS vector words: the word of vector V lives at guest address 0x8C000000 + V and holds the
 * sentinel 0xFFFFFF00 | V. Project-authored agreement, not hardware evidence. */
static const uint8_t vectors[6] = {0xB0U, 0xB4U, 0xB8U, 0xBCU, 0xC0U, 0xE0U};

#define DB_GD_VECTOR 0xBCU
#define DB_GD_SENTINEL_BASE 0xFFFFFF00U
#define DB_GD_SUPER 0U
#define DB_GD_SEND 0U
#define DB_GD_CHECK 1U
#define DB_GD_SERVER 2U
#define DB_GD_INIT 3U
#define DB_GD_DRIVE_STATUS 4U
#define DB_GD_SECTOR_MODE 10U
#define DB_GD_STANDBY 2U
#define DB_GD_NO_DISC 7U
#define DB_GD_DISC_TYPE 0x80U
#define DB_GD_MODE_SET 0U
#define DB_GD_MODE_GET 1U
#define DB_GD_MODE_WHOLE 0x1000U
#define DB_GD_MODE_DATA 0x2000U
#define DB_GD_TRACK_DEFAULT 0U
#define DB_GD_TRACK_MODE1 1024U
#define DB_GD_PIO_READ 16U
#define DB_GD_GETTOC2 19U
#define DB_GD_INIT_COMMAND 24U
#define DB_GD_CHECK_NOT_FOUND 0U
#define DB_GD_CHECK_PROCESSING 1U
#define DB_GD_CHECK_COMPLETED 2U
#define DB_GD_CHECK_FAILED 0xFFFFFFFFU
#define DB_GD_ERROR_COMMAND 1U
#define DB_GD_ERROR_RANGE 2U
#define DB_GD_ERROR_NOT_DATA 3U
#define DB_GD_ERROR_NO_RAW 4U
#define DB_GD_ERROR_READER 5U
#define DB_GD_ERROR_NO_DISC 6U
#define DB_GD_MAX_SECTORS 16U
#define DB_GD_HIGH_AREA_START 45000U
#define DB_GD_TOC_WORDS 102U
#define DB_GD_TOC_FIRST 99U
#define DB_GD_TOC_LAST 100U
#define DB_GD_TOC_LEADOUT 101U
#define DB_GD_TOC_CONTROL_SHIFT 28U
#define DB_GD_TOC_ADDRESS_SHIFT 24U
#define DB_GD_TOC_NUMBER_SHIFT 16U
#define DB_GD_TOC_DATA_CONTROL 4U
#define DB_GD_TOC_ADDRESS 1U

/* The request state holds its command while queued. */
enum { REQUEST_DONE = 1U };

static void drive_clear(db_machine *machine) {
    db_gd_state *gd = &machine->gd;
    gd->ready = 0U;
    gd->outstanding = gd->state = 0U;
    gd->next_id = 1U;
    gd->size = gd->destination = gd->count = gd->fad = gd->area = 0U;
    gd->mode[0] = DB_GD_MODE_DATA;
    gd->mode[1] = DB_GD_TRACK_DEFAULT;
    gd->mode[2] = DB_SECTOR_USER_BYTES;
    memset(gd->error, 0, sizeof(gd->error));
}

/* Reset installs the vector words for the disc profile only (the only guest RAM it writes) and
 * clears drive and request state. The real-BIOS boot profile starts with zeroed guest RAM and
 * never dispatches a sentinel, so the six synthetic vector words are not installed there. */
void db_gd_sys_reset(db_machine *machine) {
    if (machine->gd.present != 0U) db_gd_drive_reset(machine);
    if (machine->gd.present != 0U && machine->boot == 0U && machine->scene_ram != NULL)
        for (unsigned i = 0U; i < sizeof(vectors); i++) {
            uint8_t *word = machine->scene_ram + vectors[i];
            word[0] = vectors[i];
            word[1] = word[2] = word[3] = 0xFFU;
        }
    drive_clear(machine);
}

int db_gd_sys_hit(const db_machine *machine, uint32_t pc) {
    if (machine->gd.present == 0U || (pc & DB_GD_SENTINEL_BASE) != DB_GD_SENTINEL_BASE) return 0;
    for (unsigned i = 0U; i < sizeof(vectors); i++)
        if ((pc & 0xFFU) == vectors[i]) return 1;
    return 0;
}

/* Maps a guest pointer (the 0x0C, 0x8C or 0xAC forms of RAM) to a span of length bytes, or NULL. */
static uint8_t *guest_span(db_machine *machine, uint32_t pointer, uint32_t length) {
    const uint32_t form = pointer >> 24U;
    if (form != 0x0CU && form != 0x8CU && form != 0xACU) return NULL;
    if (!span_contains(DB_SCENE_RAM_BASE | (pointer & UINT32_C(0xFFFFFF)), length, DB_SCENE_RAM_BASE, DB_SCENE_RAM_SIZE)) return NULL;
    return machine->scene_ram + (pointer & UINT32_C(0xFFFFFF));
}

static void write_word(uint8_t *block, uint32_t word) {
    for (unsigned index = 0U; index < 4U; ++index) {
        block[index] = (uint8_t)word;
        word >>= 8U;
    }
}

static uint32_t drive_status(db_machine *machine, uint32_t pointer) {
    uint8_t *block = guest_span(machine, pointer, 8U);
    if (block == NULL) return UINT32_MAX;
    const int attached = machine->gd.read != NULL;
    write_word(block, attached ? DB_GD_STANDBY : DB_GD_NO_DISC);
    write_word(block + 4U, attached ? DB_GD_DISC_TYPE : 0U);
    return 0U;
}

static uint32_t sector_mode(db_machine *machine, uint32_t pointer) {
    uint8_t *block = guest_span(machine, pointer, 16U);
    if (block == NULL) return UINT32_MAX;
    uint32_t *mode = machine->gd.mode;
    const uint32_t operation = load_u32(block);
    if (operation == DB_GD_MODE_GET) {
        for (unsigned index = 0U; index < 3U; ++index)
            write_word(block + (index + 1U) * 4U, mode[index]);
        return 0U;
    }
    if (operation != DB_GD_MODE_SET) return UINT32_MAX;
    const uint32_t part = load_u32(block + 4U);
    const uint32_t type = load_u32(block + 8U);
    const uint32_t size = load_u32(block + 12U);
    if (type != DB_GD_TRACK_DEFAULT && type != DB_GD_TRACK_MODE1) return UINT32_MAX;
    if ((part != DB_GD_MODE_DATA || size != DB_SECTOR_USER_BYTES) &&
        (part != DB_GD_MODE_WHOLE || size != DB_SECTOR_RAW_BYTES)) return UINT32_MAX;
    mode[0] = part;
    mode[1] = type;
    mode[2] = size;
    return 0U;
}

static uint32_t send_command(db_machine *machine, uint32_t command, uint32_t pointer) {
    db_gd_state *gd = &machine->gd;
    if (gd->ready == 0U || gd->outstanding != 0U) return 0U;
    if (command != DB_GD_INIT_COMMAND) {
        const uint8_t *params = guest_span(machine, pointer, command == DB_GD_GETTOC2 ? 8U : 16U);
        if (params == NULL) return 0U;
        if (command == DB_GD_GETTOC2) {
            gd->area = load_u32(params);
            gd->destination = load_u32(params + 4U);
        } else {
            gd->fad = load_u32(params);
            gd->count = load_u32(params + 4U);
            gd->destination = load_u32(params + 8U);
            gd->area = load_u32(params + 12U); /* the PIO is_test word occupies this slot */
        }
    }
    gd->state = command;
    gd->outstanding = gd->next_id++;
    if (gd->next_id == 0U) gd->next_id = 1U;
    return gd->outstanding;
}

static uint32_t check_command(db_machine *machine, uint32_t id, uint32_t pointer) {
    db_gd_state *gd = &machine->gd;
    uint8_t *block = guest_span(machine, pointer, 16U);
    if (pointer != 0U && block == NULL) return DB_GD_CHECK_FAILED;
    uint32_t status[4] = {0U, 0U, 0U, 0U};
    uint32_t result = DB_GD_CHECK_NOT_FOUND;
    if (id != 0U && id == gd->outstanding) {
        result = DB_GD_CHECK_PROCESSING;
        if (gd->state == REQUEST_DONE) {
            status[0] = gd->error[0];
            status[2] = gd->size;
            result = status[0] == 0U ? DB_GD_CHECK_COMPLETED : DB_GD_CHECK_FAILED;
            gd->outstanding = gd->state = 0U;
        }
    }
    if (block != NULL)
        for (unsigned i = 0U; i < 4U; ++i) write_word(block + 4U * i, status[i]);
    return result;
}

static uint32_t toc_flags(const db_disc_track *track) {
    const uint32_t control = track->data ? DB_GD_TOC_DATA_CONTROL : 0U;
    return (control << DB_GD_TOC_CONTROL_SHIFT) | (DB_GD_TOC_ADDRESS << DB_GD_TOC_ADDRESS_SHIFT);
}

static uint32_t read_toc(db_machine *machine) {
    db_gd_state *gd = &machine->gd;
    if (gd->read == NULL) return DB_GD_ERROR_NO_DISC;
    uint8_t *block = guest_span(machine, gd->destination, DB_GD_TOC_WORDS * 4U);
    if (gd->area > 1U || block == NULL) return DB_GD_ERROR_RANGE;
    const db_disc_track *first = NULL, *last = NULL;
    memset(block, 0xFF, DB_GD_TOC_WORDS * 4U);
    for (uint32_t i = 0U; i < gd->layout.track_count; ++i) {
        const db_disc_track *track = &gd->layout.tracks[i];
        if ((track->start_lba >= DB_GD_HIGH_AREA_START) != (gd->area != 0U)) continue;
        write_word(block + (track->number - 1U) * 4U, toc_flags(track) | (track->start_lba + DB_GD_FAD_OFFSET));
        if (first == NULL) first = track;
        last = track;
    }
    if (first != NULL) {
        write_word(block + DB_GD_TOC_FIRST * 4U, toc_flags(first) | (first->number << DB_GD_TOC_NUMBER_SHIFT));
        write_word(block + DB_GD_TOC_LAST * 4U, toc_flags(last) | (last->number << DB_GD_TOC_NUMBER_SHIFT));
        write_word(block + DB_GD_TOC_LEADOUT * 4U,
                   toc_flags(last) | (last->start_lba + last->sector_count + DB_GD_FAD_OFFSET));
    }
    gd->size = DB_GD_TOC_WORDS * 4U;
    return 0U;
}

const db_disc_track *db_gd_find_track(const db_disc_layout *layout, uint32_t lba) {
    for (uint32_t i = 0U; i < layout->track_count; ++i) {
        const db_disc_track *track = &layout->tracks[i];
        const uint64_t end = (uint64_t)track->start_lba + track->sector_count;
        if (lba >= track->start_lba && lba < end) return track;
    }
    return NULL;
}

/* Callers check attachment before starting a transfer. Hold the reader guard
 * across the callback so media replacement cannot invalidate its inputs. */
db_sector_status db_gd_read_sector(db_machine *machine, uint32_t lba, db_sector_form form,
                                   uint8_t *output, size_t capacity) {
    db_gd_state *gd = &machine->gd;
    gd->in_reader = 1U;
    const db_sector_status status = gd->read(gd->context, lba, form, output, capacity);
    gd->in_reader = 0U;
    return status;
}

static uint32_t reader_error(db_sector_status status) {
    switch (status) {
    case DB_SECTOR_OUT_OF_RANGE: return DB_GD_ERROR_RANGE;
    case DB_SECTOR_NOT_DATA: return DB_GD_ERROR_NOT_DATA;
    case DB_SECTOR_NO_RAW: return DB_GD_ERROR_NO_RAW;
    default: return DB_GD_ERROR_READER;
    }
}

static uint32_t read_pio(db_machine *machine) {
    db_gd_state *gd = &machine->gd;
    if (gd->read == NULL) return DB_GD_ERROR_NO_DISC;
    if (gd->area != 0U) return DB_GD_ERROR_COMMAND;
    if (gd->fad < DB_GD_FAD_OFFSET || gd->count == 0U || gd->count > DB_GD_MAX_SECTORS)
        return DB_GD_ERROR_RANGE;
    const uint32_t lba = gd->fad - DB_GD_FAD_OFFSET;
    const uint32_t sector_size = gd->mode[2];
    const uint32_t length = gd->count * sector_size; /* both factors are bounded above */
    uint8_t *destination = guest_span(machine, gd->destination, length);
    const db_disc_track *track = db_gd_find_track(&gd->layout, lba);
    if (destination == NULL || track == NULL ||
        (uint64_t)lba + gd->count > (uint64_t)track->start_lba + track->sector_count)
        return DB_GD_ERROR_RANGE;
    if (track->data == 0U) return DB_GD_ERROR_NOT_DATA;

    const db_sector_form form = sector_size == DB_SECTOR_RAW_BYTES ? DB_SECTOR_RAW_2352 : DB_SECTOR_USER_2048;
    uint8_t scratch[DB_GD_MAX_SECTORS * DB_SECTOR_RAW_BYTES];
    for (uint32_t i = 0U; i < gd->count; ++i) {
        const db_sector_status status = db_gd_read_sector(machine, lba + i, form, scratch + i * sector_size, sector_size);
        if (status != DB_SECTOR_OK) return reader_error(status);
    }
    memcpy(destination, scratch, length);
    gd->size = length;
    return 0U;
}

static void run_server(db_machine *machine) {
    db_gd_state *gd = &machine->gd;
    if (gd->outstanding == 0U || gd->state == REQUEST_DONE) return;
    gd->size = 0U;
    gd->error[0] = 0U;
    if (gd->state == DB_GD_GETTOC2) gd->error[0] = read_toc(machine);
    if (gd->state == DB_GD_PIO_READ) gd->error[0] = read_pio(machine);
    gd->state = REQUEST_DONE;
}

/* Returns DB_STOP_BUDGET for a handled call (r0 holds the result) and DB_STOP_BIOS_VECTOR for any other. */
db_stop db_gd_sys_call(db_machine *machine, uint32_t pc) {
    uint32_t *r = machine->state.gpr;
    /* Counted by the BIOS vector word that produced the hit, before the function guard. */
    for (unsigned i = 0U; i < sizeof(vectors); ++i)
        if ((pc & 0xFFU) == vectors[i]) { ++machine->counters.syscalls[i]; break; }
    if (pc != (DB_GD_SENTINEL_BASE | DB_GD_VECTOR) || r[6] != DB_GD_SUPER) return DB_STOP_BIOS_VECTOR;
    switch (r[7]) {
    case DB_GD_SEND:
        if (r[4] != DB_GD_PIO_READ && r[4] != DB_GD_GETTOC2 && r[4] != DB_GD_INIT_COMMAND)
            return DB_STOP_BIOS_VECTOR;
        r[0] = send_command(machine, r[4], r[5]);
        break;
    case DB_GD_CHECK:
        r[0] = check_command(machine, r[4], r[5]);
        break;
    case DB_GD_SERVER:
        run_server(machine);
        r[0] = 0U;
        break;
    case DB_GD_INIT:
        drive_clear(machine);
        machine->gd.ready = 1U;
        r[0] = 0U;
        break;
    case DB_GD_DRIVE_STATUS:
        r[0] = drive_status(machine, r[4]);
        break;
    case DB_GD_SECTOR_MODE:
        r[0] = sector_mode(machine, r[4]);
        break;
    default:
        return DB_STOP_BIOS_VECTOR;
    }
    return DB_STOP_BUDGET;
}

db_status db_set_sector_reader(db_machine *machine, db_sector_read read, void *context,
                               const db_disc_layout *layout) {
    if (machine == NULL || machine->gd.in_reader != 0U) return DB_INVALID_ARGUMENT;
    if (machine->gd.present == 0U) return DB_UNSUPPORTED;
    if (read == NULL) {
        machine->gd.read = NULL;
        machine->gd.context = NULL;
        memset(&machine->gd.layout, 0, sizeof(machine->gd.layout));
    } else {
        if (layout == NULL || !layout_valid(layout)) return DB_INVALID_ARGUMENT;
        machine->gd.read = read;
        machine->gd.context = context;
        memset(&machine->gd.layout, 0, sizeof(machine->gd.layout));
        machine->gd.layout.track_count = layout->track_count;
        memcpy(machine->gd.layout.tracks, layout->tracks, layout->track_count * sizeof(layout->tracks[0]));
    }
    db_gd_drive_reset(machine);
    drive_clear(machine);
    return DB_OK;
}
