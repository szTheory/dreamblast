#include "db_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "gd_g1:%d: %s\n", __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define G1_DATA UINT32_C(0xA05F7080)
#define G1_ERROR UINT32_C(0xA05F7084)
#define G1_REASON UINT32_C(0xA05F7088)
#define G1_SECTOR UINT32_C(0xA05F708C)
#define G1_COUNT_LOW UINT32_C(0xA05F7090)
#define G1_COUNT_HIGH UINT32_C(0xA05F7094)
#define G1_STATUS UINT32_C(0xA05F709C)
#define G1_ALTSTATUS UINT32_C(0xA05F7018)
#define G1_DMA_GDRC UINT32_C(0xA05F74A0)
#define G1_DMA_APRO UINT32_C(0xA05F74B8)
#define G1_DMA_STAR UINT32_C(0xA05F7404)
#define G1_DMA_LEN UINT32_C(0xA05F7408)
#define G1_DMA_DIR UINT32_C(0xA05F740C)
#define G1_DMA_EN UINT32_C(0xA05F7414)
#define G1_DMA_ST UINT32_C(0xA05F7418)
#define G1_DMA_STARD UINT32_C(0xA05F74F4)
#define G1_DMA_LEND UINT32_C(0xA05F74F8)
#define G1_PACKET 0xA0U
#define G1_BUSY 0x80U
#define G1_DRQ 0x08U
#define G1_ERR 0x01U

/* Probe-only accessors the GD unit owns; the public header is at its Core stop, so the test declares
 * them itself, exactly as the probe driver does. */
extern uint32_t db_gd_probe_packet_size(const db_machine *machine);
extern uint32_t db_gd_probe_packet_word(const db_machine *machine, unsigned index);
extern uint32_t db_gd_probe_phase(const db_machine *machine);
extern uint32_t db_gd_probe_status(const db_machine *machine);

enum { MOV_B_STORE, MOV_W_STORE, MOV_B_LOAD, MOV_W_LOAD, NOP, MOV_L_STORE, MOV_L_LOAD };

/* Keep protocol checks on the same instruction and bus path as a guest. */
static const uint8_t instructions[] = {
    0x10, 0x22, /* mov.b r1,@r2 */
    0x11, 0x22, /* mov.w r1,@r2 */
    0x20, 0x63, /* mov.b @r2,r3 */
    0x21, 0x63, /* mov.w @r2,r3 */
    0x09, 0x00, /* nop */
    0x12, 0x22, /* mov.l r1,@r2 */
    0x22, 0x63  /* mov.l @r2,r3 */
};

typedef struct {
    unsigned calls;
    uint32_t lba[64];
    db_sector_form form[64];
    uint32_t fail_lba;
    db_sector_status failure;
} g1_reader;

static const db_disc_layout layout = {
    3U, {{1U, 0U, 3U, 1U}, {2U, 3U, 2U, 0U}, {3U, 45000U, 2U, 1U}}
};

/* A 32-sector data track so a 17-sector DMA read is inside one track. */
static const db_disc_layout dma_layout = {1U, {{1U, 0U, 32U, 1U}}};

static uint8_t sector_byte(uint32_t lba, db_sector_form form, size_t offset) {
    return (uint8_t)(lba * 17U + (unsigned)form * 29U + offset * 13U + offset / 256U);
}

static db_sector_status read_sector(void *context, uint32_t lba, db_sector_form form,
                                   uint8_t *out, size_t capacity) {
    g1_reader *reader = context;
    REQUIRE(reader->calls < sizeof(reader->lba) / sizeof(reader->lba[0]));
    reader->lba[reader->calls] = lba;
    reader->form[reader->calls++] = form;
    if (lba == reader->fail_lba) return reader->failure;
    const size_t size = form == DB_SECTOR_USER_2048 ? DB_SECTOR_USER_BYTES : DB_SECTOR_RAW_BYTES;
    REQUIRE(capacity >= size);
    for (size_t i = 0U; i < size; ++i) out[i] = sector_byte(lba, form, i);
    return DB_SECTOR_OK;
}

static db_machine *make_machine(g1_reader *reader) {
    db_machine *machine = NULL;
    REQUIRE(db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK);
    REQUIRE(db_load(machine, instructions, sizeof(instructions),
                    DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
    if (reader != NULL) {
        reader->calls = 0U;
        reader->fail_lba = UINT32_MAX;
        REQUIRE(db_set_sector_reader(machine, read_sector, reader, &layout) == DB_OK);
    }
    return machine;
}

/* The boot profile executes from the attached BIOS, so the same instruction table is copied to ROM
 * offset 0 (the reset vector). The security state is set directly so the task file is unlocked; the
 * checksum path itself is proven in test_boot_cpu.c. */
static uint8_t boot_bios[DB_BIOS_BYTES];
static uint8_t boot_flash[DB_FLASH_BYTES];

static db_machine *make_boot_machine(g1_reader *reader) {
    memset(boot_bios, 0, sizeof(boot_bios));
    memset(boot_flash, 0, sizeof(boot_flash));
    memcpy(boot_bios, instructions, sizeof(instructions));
    db_machine *machine = NULL;
    REQUIRE(db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK);
    REQUIRE(db_set_firmware(machine, boot_bios, boot_flash) == DB_OK);
    if (reader != NULL) {
        reader->calls = 0U;
        reader->fail_lba = UINT32_MAX;
        REQUIRE(db_set_sector_reader(machine, read_sector, reader, &layout) == DB_OK);
    }
    machine->gd.sec_state = 3U;
    return machine;
}

static uint32_t step_at(db_machine *machine, uint32_t base, unsigned instruction, uint32_t address,
                        uint32_t value) {
    db_run_result result;
    machine->state.pc = base + 2U * instruction;
    machine->state.gpr[1] = value;
    machine->state.gpr[2] = address;
    REQUIRE(db_run(machine, 1U, &result) == DB_OK);
    REQUIRE(result.stop == DB_STOP_BUDGET && result.retired == 1U);
    return machine->state.gpr[3];
}

static uint32_t step(db_machine *machine, unsigned instruction, uint32_t address, uint32_t value) {
    return step_at(machine, DB_PROGRAM_ENTRY, instruction, address, value);
}

static uint8_t byte_at(db_machine *machine, uint32_t address) {
    return (uint8_t)step(machine, MOV_B_LOAD, address, 0U);
}

static void write_byte(db_machine *machine, uint32_t address, uint8_t value) {
    (void)step(machine, MOV_B_STORE, address, value);
}

/* The boot-profile variants run the same table from ROM at DB_BOOT_RESET_PC. */
static uint8_t boot_byte_at(db_machine *machine, uint32_t address) {
    return (uint8_t)step_at(machine, DB_BOOT_RESET_PC, MOV_B_LOAD, address, 0U);
}

static void boot_write_byte(db_machine *machine, uint32_t address, uint8_t value) {
    (void)step_at(machine, DB_BOOT_RESET_PC, MOV_B_STORE, address, value);
}

static void boot_send_packet(db_machine *machine, const uint8_t bytes[12], uint16_t limit) {
    boot_write_byte(machine, G1_COUNT_LOW, (uint8_t)limit);
    boot_write_byte(machine, G1_COUNT_HIGH, (uint8_t)(limit >> 8U));
    boot_write_byte(machine, G1_STATUS, G1_PACKET);
    for (unsigned i = 0U; i < 12U; i += 2U) {
        const uint16_t word = (uint16_t)(bytes[i] | (uint16_t)bytes[i + 1U] << 8U);
        (void)step_at(machine, DB_BOOT_RESET_PC, MOV_W_STORE, G1_DATA, word);
    }
}

static uint8_t boot_wait_ready(db_machine *machine) {
    for (unsigned i = 0U; i < 32U; ++i) {
        const uint8_t status = boot_byte_at(machine, G1_ALTSTATUS);
        if ((status & G1_BUSY) == 0U) return status;
    }
    REQUIRE(0);
    return 0U;
}

static uint16_t boot_data_word(db_machine *machine) {
    return (uint16_t)step_at(machine, DB_BOOT_RESET_PC, MOV_W_LOAD, G1_DATA, 0U);
}

static void boot_write_long(db_machine *machine, uint32_t address, uint32_t value) {
    (void)step_at(machine, DB_BOOT_RESET_PC, MOV_L_STORE, address, value);
}

static uint32_t boot_long_at(db_machine *machine, uint32_t address) {
    return step_at(machine, DB_BOOT_RESET_PC, MOV_L_LOAD, address, 0U);
}

static unsigned boot_collect(db_machine *machine, uint8_t *out, unsigned capacity) {
    unsigned done = 0U;
    for (;;) {
        const uint8_t status = boot_wait_ready(machine);
        if ((status & G1_DRQ) == 0U) break;
        const uint16_t size = (uint16_t)(boot_byte_at(machine, G1_COUNT_LOW) |
            (uint16_t)boot_byte_at(machine, G1_COUNT_HIGH) << 8U);
        REQUIRE(done + size <= capacity);
        for (uint16_t i = 0U; i < size; i += 2U) {
            const uint16_t word = boot_data_word(machine);
            out[done++] = (uint8_t)word;
            if (i + 1U < size) out[done++] = (uint8_t)(word >> 8U);
        }
    }
    return done;
}

static uint16_t data_word(db_machine *machine) {
    return (uint16_t)step(machine, MOV_W_LOAD, G1_DATA, 0U);
}

static void send_packet(db_machine *machine, const uint8_t bytes[12], uint16_t limit) {
    write_byte(machine, G1_COUNT_LOW, (uint8_t)limit);
    write_byte(machine, G1_COUNT_HIGH, (uint8_t)(limit >> 8U));
    write_byte(machine, G1_STATUS, G1_PACKET);
    for (unsigned i = 0U; i < 12U; i += 2U) {
        const uint16_t word = (uint16_t)(bytes[i] | (uint16_t)bytes[i + 1U] << 8U);
        (void)step(machine, MOV_W_STORE, G1_DATA, word);
    }
}

static uint8_t wait_ready(db_machine *machine) {
    for (unsigned i = 0U; i < 32U; ++i) {
        const uint8_t status = byte_at(machine, G1_ALTSTATUS);
        if ((status & G1_BUSY) == 0U) return status;
    }
    REQUIRE(0);
    return 0U;
}

static void expect_bytes(db_machine *machine, const uint8_t *expected, unsigned length, unsigned limit) {
    unsigned done = 0U;
    while (done < length) {
        const uint8_t status = wait_ready(machine);
        REQUIRE((status & (G1_ERR | G1_DRQ)) == G1_DRQ);
        const uint16_t low = byte_at(machine, G1_COUNT_LOW);
        const uint16_t size = (uint16_t)(low | (uint16_t)byte_at(machine, G1_COUNT_HIGH) << 8U);
        const unsigned remaining = length - done;
        REQUIRE(size == (limit != 0U && limit < remaining ? limit : remaining));
        for (uint16_t i = 0U; i < size; i += 2U) {
            const uint16_t word = data_word(machine);
            REQUIRE((uint8_t)word == expected[done + i]);
            if (i + 1U < size) REQUIRE((uint8_t)(word >> 8U) == expected[done + i + 1U]);
            if (i == 0U && size > 2U) {
                const uint16_t next_low = byte_at(machine, G1_COUNT_LOW);
                const uint16_t next_size = (uint16_t)(next_low | (uint16_t)byte_at(machine, G1_COUNT_HIGH) << 8U);
                REQUIRE(next_size == size - 2U);
            }
        }
        done += size;
    }
    REQUIRE((wait_ready(machine) & (G1_ERR | G1_DRQ)) == 0U);
}

/* Collects a prepared data-in reply until the drive returns to idle. */
static unsigned collect_bytes(db_machine *machine, uint8_t *out, unsigned capacity) {
    unsigned done = 0U;
    for (;;) {
        const uint8_t status = wait_ready(machine);
        if ((status & G1_DRQ) == 0U) break;
        const uint16_t size = (uint16_t)(byte_at(machine, G1_COUNT_LOW) |
            (uint16_t)byte_at(machine, G1_COUNT_HIGH) << 8U);
        REQUIRE(done + size <= capacity);
        for (uint16_t i = 0U; i < size; i += 2U) {
            const uint16_t word = data_word(machine);
            out[done++] = (uint8_t)word;
            if (i + 1U < size) out[done++] = (uint8_t)(word >> 8U);
        }
    }
    return done;
}

/* The documented 0x71 extraction: advance one, read a skip byte, skip = byte - 2, advance skip, copy
 * the next byte. */
static unsigned extract_security(const uint8_t *stream, unsigned length, uint8_t *out,
                                 unsigned capacity) {
    unsigned at = 0U, n = 0U;
    while (n < capacity) {
        at += 1U;
        if (at >= length) break;
        const unsigned skip = (unsigned)stream[at] >= 2U ? (unsigned)stream[at] - 2U : 0U;
        at += skip + 1U;
        if (at >= length) break;
        out[n++] = stream[at];
        at += 1U;
    }
    return n;
}

static void expect_failure(db_machine *machine, const uint8_t packet[12], uint8_t key, uint8_t asc) {
    send_packet(machine, packet, 0U);
    REQUIRE(wait_ready(machine) == 0x51U);
    REQUIRE(byte_at(machine, 0xA05F7088U) == 3U);
    REQUIRE(byte_at(machine, G1_ERROR) == (uint8_t)(key << 4U | (key == 5U ? 4U : 0U)));
    const uint8_t sense[12] = {0x13U, 0U, 0U, 0U, 10U};
    const uint8_t expected[10] = {0xF0U, 0U, key, 0U, 0U, 0U, 0U, 0U, asc, 0U};
    send_packet(machine, sense, 0U);
    expect_bytes(machine, expected, sizeof(expected), 0U);
}

static void read_packet(uint8_t out[12], uint8_t form, uint32_t fad, uint32_t count) {
    memset(out, 0, 12U);
    out[0] = 0x30U;
    out[1] = form;
    out[2] = (uint8_t)(fad >> 16U);
    out[3] = (uint8_t)(fad >> 8U);
    out[4] = (uint8_t)fad;
    out[8] = (uint8_t)(count >> 16U);
    out[9] = (uint8_t)(count >> 8U);
    out[10] = (uint8_t)count;
}

static void read_modes(void) {
    g1_reader reader = {0};
    db_machine *machine = make_machine(&reader);
    uint8_t packet[12];
    uint8_t expected[2U * DB_SECTOR_RAW_BYTES];
    static const struct {
        uint8_t mode;
        db_sector_form form;
        unsigned size;
        uint16_t chunk;
    } cases[] = {
        {0x20U, DB_SECTOR_USER_2048, DB_SECTOR_USER_BYTES, 514U},
        {0x10U, DB_SECTOR_RAW_2352, DB_SECTOR_RAW_BYTES, 0U}
    };
    for (unsigned i = 0U; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        reader.calls = 0U;
        read_packet(packet, cases[i].mode, 151U, 2U);
        send_packet(machine, packet, cases[i].chunk);
        REQUIRE(reader.calls == 0U);
        for (unsigned sector = 0U; sector < 2U; ++sector)
            for (unsigned offset = 0U; offset < cases[i].size; ++offset)
                expected[sector * cases[i].size + offset] =
                    sector_byte(1U + sector, cases[i].form, offset);
        expect_bytes(machine, expected, 2U * cases[i].size, cases[i].chunk);
        REQUIRE(reader.calls == 2U && reader.lba[0] == 1U && reader.lba[1] == 2U);
        REQUIRE(reader.form[0] == cases[i].form && reader.form[1] == cases[i].form);
    }
    db_destroy(machine);
}

static void read_failures(void) {
    g1_reader reader = {0};
    db_machine *machine = make_machine(&reader);
    uint8_t packet[12] = {0xFFU};
    expect_failure(machine, packet, 5U, 0x20U);
    packet[0] = 0x32U;
    expect_failure(machine, packet, 5U, 0x20U);
    read_packet(packet, 0x20U, 45152U, 1U);
    expect_failure(machine, packet, 5U, 0x21U);
    read_packet(packet, 0x20U, 149U, 1U);
    expect_failure(machine, packet, 5U, 0x21U);
    read_packet(packet, 0x20U, 150U, 0U);
    expect_failure(machine, packet, 5U, 0x21U);
    read_packet(packet, 0x20U, 150U, 17U);
    expect_failure(machine, packet, 5U, 0x21U);
    read_packet(packet, 0x20U, 152U, 2U);
    expect_failure(machine, packet, 5U, 0x21U);
    read_packet(packet, 0x20U, 153U, 1U);
    expect_failure(machine, packet, 5U, 0x64U);
    read_packet(packet, 0x30U, 150U, 1U);
    expect_failure(machine, packet, 5U, 0x24U);
    REQUIRE(reader.calls == 0U);

    reader.fail_lba = 0U;
    reader.failure = DB_SECTOR_NO_RAW;
    read_packet(packet, 0x10U, 150U, 1U);
    expect_failure(machine, packet, 5U, 0x24U);
    REQUIRE(reader.calls == 1U && reader.lba[0] == 0U && reader.form[0] == DB_SECTOR_RAW_2352);
    reader.calls = 0U;
    reader.fail_lba = 1U;
    reader.failure = DB_SECTOR_IO_ERROR;
    read_packet(packet, 0x20U, 150U, 2U);
    expect_failure(machine, packet, 3U, 0x11U);
    REQUIRE(reader.calls == 2U && reader.lba[0] == 0U && reader.lba[1] == 1U);

    REQUIRE(db_set_sector_reader(machine, NULL, NULL, NULL) == DB_OK);
    read_packet(packet, 0x20U, 150U, 1U);
    expect_failure(machine, packet, 2U, 0x3AU);
    const uint8_t unit[12] = {0U};
    send_packet(machine, unit, 0U);
    REQUIRE(wait_ready(machine) == 0x50U);
    const uint8_t detached_status[12] = {0x10U, 0U, 0U, 0U, 2U};
    const uint8_t detached[2] = {7U, 0U};
    send_packet(machine, detached_status, 0U);
    expect_bytes(machine, detached, sizeof(detached), 0U);
    REQUIRE(reader.calls == 2U);
    db_destroy(machine);
}

static void reset_paths(void) {
    g1_reader reader = {0};
    g1_reader replacement = {.fail_lba = UINT32_MAX};
    db_machine *machine = make_machine(&reader);
    uint8_t packet[12];
    read_packet(packet, 0x20U, 150U, 2U);
    send_packet(machine, packet, 0U);
    REQUIRE((byte_at(machine, G1_ALTSTATUS) & G1_BUSY) != 0U);
    REQUIRE(db_reset(machine) == DB_OK);
    REQUIRE(byte_at(machine, G1_ALTSTATUS) == 0x50U && reader.calls == 0U);
    send_packet(machine, packet, 0U);
    REQUIRE(db_set_sector_reader(machine, read_sector, &replacement, &layout) == DB_OK);
    for (unsigned i = 0U; i < 16U; ++i) (void)step(machine, NOP, 0U, 0U);
    REQUIRE(byte_at(machine, G1_ALTSTATUS) == 0x50U);
    REQUIRE(reader.calls == 0U && replacement.calls == 0U);

    const uint8_t unit[12] = {0U};
    send_packet(machine, unit, 0U);
    REQUIRE(wait_ready(machine) == 0x50U);
    write_byte(machine, G1_STATUS, G1_PACKET);
    REQUIRE(byte_at(machine, 0xA05F7088U) == 1U);
    (void)step(machine, MOV_W_STORE, G1_DATA, 0x30U);
    write_byte(machine, G1_ALTSTATUS, 0x04U);
    write_byte(machine, G1_ALTSTATUS, 0x00U);
    REQUIRE(wait_ready(machine) == 0x50U);

    uint8_t output = 0xA5U;
    REQUIRE(db_read_memory(machine, G1_DATA, &output, 1U) != DB_OK && output == 0xA5U);
    machine->state.pc = DB_PROGRAM_ENTRY + 2U * MOV_L_STORE;
    machine->state.gpr[1] = 0xA0U;
    machine->state.gpr[2] = G1_STATUS;
    db_run_result result;
    REQUIRE(db_run(machine, 1U, &result) == DB_OK);
    /* The GD-ROM block is a 1/2-byte window, so a longword store is the refused width. */
    REQUIRE(result.stop == DB_STOP_STORE_FAULT && result.retired == 0U);
    db_destroy(machine);
}

static void metadata(void) {
    g1_reader reader = {0};
    db_machine *machine = make_machine(&reader);
    const uint8_t request_status[12] = {0x10U, 0U, 0U, 0U, 10U};
    const uint8_t status[10] = {2U, 0x80U, 0x41U, 1U, 1U, 0U, 0U, 150U, 8U, 0U};
    send_packet(machine, request_status, 4U);
    expect_bytes(machine, status, sizeof(status), 4U);
    const uint8_t status_slice[12] = {0x10U, 0U, 2U, 0U, 3U};
    send_packet(machine, status_slice, 0U);
    expect_bytes(machine, status + 2U, 3U, 0U);

    const uint8_t request_mode[12] = {0x11U, 0U, 0U, 0U, 32U};
    uint8_t mode[32] = {0U, 0U, 0U, 0U, 0U, 0xB4U, 0x19U, 0U, 0U, 8U};
    memset(mode + 10U, ' ', sizeof(mode) - 10U);
    send_packet(machine, request_mode, 0U);
    expect_bytes(machine, mode, sizeof(mode), 0U);
    const uint8_t set_mode[12] = {0x12U, 0U, 0U, 0U, 2U};
    send_packet(machine, set_mode, 0U);
    REQUIRE(wait_ready(machine) == 0x58U);
    REQUIRE(byte_at(machine, 0xA05F7088U) == 0U);
    (void)step(machine, MOV_W_STORE, G1_DATA, 0x0100U);
    REQUIRE(wait_ready(machine) == 0x50U);
    mode[1] = 1U;
    send_packet(machine, request_mode, 0U);
    expect_bytes(machine, mode, sizeof(mode), 0U);
    const uint8_t mode_patch[12] = {0x12U, 0U, 2U, 0U, 1U};
    send_packet(machine, mode_patch, 0U);
    REQUIRE(wait_ready(machine) == 0x58U);
    (void)step(machine, MOV_W_STORE, G1_DATA, 0xFF42U);
    REQUIRE(wait_ready(machine) == 0x50U);
    const uint8_t request_mode_slice[12] = {0x11U, 0U, 2U, 0U, 2U};
    const uint8_t mode_slice[2] = {0x42U, 0U};
    send_packet(machine, request_mode_slice, 0U);
    expect_bytes(machine, mode_slice, sizeof(mode_slice), 0U);

    const uint8_t request_toc[12] = {0x14U, 1U, 0U, 1U, 0x98U};
    uint8_t toc[408];
    memset(toc, 0xFF, sizeof(toc));
    memcpy(toc + 8U, (uint8_t[]){0x41U, 0U, 0xB0U, 0x5EU}, 4U);
    memcpy(toc + 396U, (uint8_t[]){0x41U, 3U, 0U, 0U}, 4U);
    memcpy(toc + 400U, (uint8_t[]){0x41U, 3U, 0U, 0U}, 4U);
    memcpy(toc + 404U, (uint8_t[]){0x41U, 0U, 0xB0U, 0x60U}, 4U);
    send_packet(machine, request_toc, 64U);
    expect_bytes(machine, toc, sizeof(toc), 64U);

    const uint8_t request_session[12] = {0x15U, 0U, 0U, 0U, 6U};
    const uint8_t session[6] = {2U, 0U, 2U, 0U, 0xB0U, 0x60U};
    send_packet(machine, request_session, 0U);
    expect_bytes(machine, session, sizeof(session), 0U);
    REQUIRE(reader.calls == 0U);
    db_destroy(machine);
}

static void profile_and_peek(void) {
    g1_reader reader = {0};
    db_machine *machine = make_machine(&reader);
    uint8_t packet[12];
    read_packet(packet, 0x20U, 151U, 1U);
    send_packet(machine, packet, 0U);
    REQUIRE(wait_ready(machine) == 0x58U);
    uint8_t output[2] = {0xA5U, 0x5AU};
    REQUIRE(db_read_memory(machine, G1_DATA, output, sizeof(output)) != DB_OK);
    REQUIRE(output[0] == 0xA5U && output[1] == 0x5AU);
    REQUIRE(data_word(machine) == (uint16_t)(17U | 30U << 8U));
    REQUIRE(reader.calls == 1U && reader.lba[0] == 1U && reader.form[0] == DB_SECTOR_USER_2048);
    db_destroy(machine);

    REQUIRE(db_create(DB_PROGRAM_PROFILE_ID, &machine) == DB_OK);
    REQUIRE(db_load(machine, instructions, sizeof(instructions),
                    DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
    machine->state.pc = DB_PROGRAM_ENTRY + 2U * MOV_B_LOAD;
    machine->state.gpr[2] = G1_STATUS;
    machine->state.gpr[3] = 0xA5U;
    db_run_result result;
    REQUIRE(db_run(machine, 1U, &result) == DB_OK);
    REQUIRE(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U);
    REQUIRE(result.fault_address == G1_STATUS && machine->state.gpr[3] == 0xA5U);
    db_destroy(machine);
}

static db_snapshot timed_packet(unsigned budget, int read) {
    g1_reader reader = {0};
    db_machine *machine = make_machine(&reader);
    static const uint8_t program[] = {
        0x10, 0x22, /* mov.b r1,@r2: PACKET */
        0x01, 0x24, /* mov.w r0,@r4: packet word 0 */
        0x91, 0x24, /* mov.w r9,@r4: packet word 1 */
        0xA1, 0x24, /* mov.w r10,@r4: packet word 2 */
        0xB1, 0x24, /* mov.w r11,@r4: packet word 3 */
        0xC1, 0x24, /* mov.w r12,@r4: packet word 4 */
        0xD1, 0x24, /* mov.w r13,@r4: packet word 5 */
        0x50, 0x66, /* mov.b @r5,r6: busy */
        0x09, 0x00,
        0x09, 0x00,
        0x09, 0x00,
        0x09, 0x00,
        0x09, 0x00,
        0x50, 0x68, /* mov.b @r5,r8: still busy at guest tick 13 */
        0x50, 0x67, /* mov.b @r5,r7: completed at guest tick 14 */
        0x41, 0x6E, /* mov.w @r4,r14: first FIFO word */
        0x0B, 0x00, /* rts */
        0x09, 0x00  /* nop delay slot */
    };
    REQUIRE(db_load(machine, program, sizeof(program), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
    uint8_t packet[12] = {0U};
    if (read) read_packet(packet, 0x20U, 151U, 1U);
    const unsigned packet_registers[] = {0U, 9U, 10U, 11U, 12U, 13U};
    for (unsigned i = 0U; i < 6U; ++i)
        machine->state.gpr[packet_registers[i]] = packet[2U * i] | (uint32_t)packet[2U * i + 1U] << 8U;
    machine->state.gpr[1] = G1_PACKET;
    machine->state.gpr[2] = G1_STATUS;
    machine->state.gpr[4] = G1_DATA;
    machine->state.gpr[5] = G1_ALTSTATUS;
    db_snapshot snapshot;
    for (unsigned i = 0U; i < 20U; ++i) {
        db_run_result result;
        REQUIRE(db_run(machine, budget, &result) == DB_OK);
        if (result.stop == DB_STOP_PROGRAM_RETURN) {
            REQUIRE(db_inspect(machine, &snapshot) == DB_OK);
            REQUIRE(snapshot.retired == 18U && snapshot.pending_branch == 0U);
            REQUIRE((uint8_t)snapshot.gpr[6] == 0xD0U);
            REQUIRE((uint8_t)snapshot.gpr[8] == 0xD0U);
            REQUIRE((uint8_t)snapshot.gpr[7] == (read ? 0x58U : 0x50U));
            REQUIRE((uint16_t)snapshot.gpr[14] == (read ? (17U | 30U << 8U) : 0xFFFFU));
            REQUIRE(reader.calls == (read ? 1U : 0U));
            if (read) REQUIRE(reader.lba[0] == 1U && reader.form[0] == DB_SECTOR_USER_2048);
            db_destroy(machine);
            return snapshot;
        }
        REQUIRE(result.stop == DB_STOP_BUDGET && result.retired == budget);
    }
    REQUIRE(0);
    return (db_snapshot){0};
}

static void ata_commands(void) {
    g1_reader reader = {0};
    db_machine *machine = make_machine(&reader);
    /* The post-reset task file (SPI 1.30 §3.3.1.1): outside a packet the shared registers carry the
     * ATA cylinder low/high, sector number and sector count, and the error register reports 0x01. */
    REQUIRE(byte_at(machine, G1_COUNT_LOW) == 0x14U);
    REQUIRE(byte_at(machine, G1_COUNT_HIGH) == 0xEBU);
    REQUIRE(byte_at(machine, G1_ERROR) == 0x01U);
    REQUIRE(byte_at(machine, G1_SECTOR) == 0x01U);
    REQUIRE(byte_at(machine, G1_REASON) == 0x01U);
    /* 0x90 Execute Device Diagnostic completes and reports normal. */
    write_byte(machine, G1_STATUS, 0x90U);
    REQUIRE(wait_ready(machine) == 0x50U);
    REQUIRE(byte_at(machine, G1_ERROR) == 0x01U);
    /* 0xEF Set Features accepts feature 0x13 with sector count 0x22 (Multi Word DMA mode 2). */
    write_byte(machine, G1_ERROR, 0x13U);
    write_byte(machine, G1_REASON, 0x22U);
    write_byte(machine, G1_STATUS, 0xEFU);
    REQUIRE(wait_ready(machine) == 0x50U);
    /* An unaccepted Set Features value fails with key 5 / asc 0x24. */
    write_byte(machine, G1_ERROR, 0x13U);
    write_byte(machine, G1_REASON, 0x23U);
    write_byte(machine, G1_STATUS, 0xEFU);
    REQUIRE(wait_ready(machine) == 0x51U);
    REQUIRE(byte_at(machine, G1_ERROR) == 0x54U);
    REQUIRE(byte_at(machine, G1_REASON) == 3U);
    /* 0xA1 Identify Device returns the 80-byte SPI Table 3.5 layout. */
    write_byte(machine, G1_STATUS, 0x08U);
    write_byte(machine, G1_COUNT_LOW, 0U);
    write_byte(machine, G1_COUNT_HIGH, 0U);
    write_byte(machine, G1_STATUS, 0xA1U);
    uint8_t identify[80];
    memset(identify, 0, sizeof(identify));
    memcpy(identify + 0x10U, "DREAMBLAST", 10U);
    memcpy(identify + 0x20U, "VIRTUAL GD-ROM", 14U);
    memcpy(identify + 0x30U, "DB-0.1", 6U);
    expect_bytes(machine, identify, sizeof(identify), 0U);
    /* 0x08 Soft Reset applies the post-reset task file again. */
    write_byte(machine, G1_STATUS, 0x08U);
    REQUIRE(wait_ready(machine) == 0x50U);
    REQUIRE(byte_at(machine, G1_COUNT_LOW) == 0x14U && byte_at(machine, G1_COUNT_HIGH) == 0xEBU);
    REQUIRE(byte_at(machine, G1_ERROR) == 0x01U);
    /* An unknown ATA command fails with key 5 / asc 0x20. */
    write_byte(machine, G1_STATUS, 0x42U);
    REQUIRE(wait_ready(machine) == 0x51U);
    REQUIRE(byte_at(machine, G1_ERROR) == 0x54U);
    REQUIRE(byte_at(machine, G1_REASON) == 3U);
    db_destroy(machine);
}

static void boot_profile_tick(void) {
    g1_reader reader = {0};
    db_machine *machine = make_boot_machine(&reader);
    REQUIRE(boot_byte_at(machine, G1_ALTSTATUS) == 0x50U);
    const uint8_t unit[12] = {0U};
    boot_send_packet(machine, unit, 0U);
    REQUIRE((boot_byte_at(machine, G1_ALTSTATUS) & G1_BUSY) != 0U);
    /* The existing common retirement tick serves the boot profile: after the G1 delay the packet
     * completes with no new tick call in src/db_cpu.c. */
    for (unsigned i = 0U; i < 8U; ++i) (void)step_at(machine, DB_BOOT_RESET_PC, NOP, 0U, 0U);
    REQUIRE(boot_byte_at(machine, G1_ALTSTATUS) == 0x50U);
    REQUIRE(machine->counters.g1_commands != 0U && machine->counters.g1_reads != 0U);
    db_destroy(machine);
}

static void spi_extended(void) {
    g1_reader reader = {0};
    db_machine *machine = make_machine(&reader);
    /* Boot-set accepted packets complete with status GOOD and a declared no-data reply. */
    static const uint8_t boot_set[] = {0x16U, 0x20U, 0x21U, 0x22U, 0x72U, 0x73U};
    for (unsigned i = 0U; i < sizeof(boot_set); ++i) {
        const uint8_t packet[12] = {boot_set[i]};
        send_packet(machine, packet, 0U);
        REQUIRE(wait_ready(machine) == 0x50U);
    }
    /* 0x70 SYS_CHK_SECU accepts 0x1F and 0x9F and completes with no data phase. */
    const uint8_t check[12] = {0x70U, 0x1FU};
    send_packet(machine, check, 0U);
    REQUIRE(wait_ready(machine) == 0x50U);
    const uint8_t recheck[12] = {0x70U, 0x9FU};
    send_packet(machine, recheck, 0U);
    REQUIRE(wait_ready(machine) == 0x50U);
    /* 0x40 GET_SCD returns the declared fixed subcode status block. */
    const uint8_t scd[12] = {0x40U};
    send_packet(machine, scd, 0U);
    uint8_t scd_reply[16];
    REQUIRE(collect_bytes(machine, scd_reply, sizeof(scd_reply)) == 5U);
    REQUIRE(scd_reply[0] == 0U && scd_reply[2] == 0x01U && scd_reply[4] == 0U);
    /* 0x31 CD_READ2 reuses the 0x30 sector read. */
    uint8_t packet[12];
    read_packet(packet, 0x20U, 151U, 1U);
    packet[0] = 0x31U;
    send_packet(machine, packet, 0U);
    uint8_t expected[DB_SECTOR_USER_BYTES];
    for (unsigned i = 0U; i < sizeof(expected); ++i)
        expected[i] = sector_byte(1U, DB_SECTOR_USER_2048, i);
    expect_bytes(machine, expected, sizeof(expected), 0U);
    REQUIRE(reader.calls == 1U && reader.lba[0] == 1U && reader.form[0] == DB_SECTOR_USER_2048);
    /* A bad 0x70 parameter fails with key 5 / asc 0x24; an unlisted packet fails with key 5 / asc 0x20. */
    const uint8_t bad_check[12] = {0x70U, 0x00U};
    expect_failure(machine, bad_check, 5U, 0x24U);
    const uint8_t unlisted[12] = {0x32U};
    expect_failure(machine, unlisted, 5U, 0x20U);
    /* 0x71 returns a fixed reply that extracts to 43 bytes beginning 0x1F, deterministically. */
    const uint8_t request[12] = {0x71U, 0x1FU};
    uint8_t first[512], second[512];
    send_packet(machine, request, 0U);
    const unsigned first_length = collect_bytes(machine, first, sizeof(first));
    send_packet(machine, request, 0U);
    const unsigned second_length = collect_bytes(machine, second, sizeof(second));
    REQUIRE(first_length == second_length && memcmp(first, second, first_length) == 0);
    uint8_t payload[64];
    REQUIRE(extract_security(first, first_length, payload, sizeof(payload)) == 43U);
    REQUIRE(payload[0] == 0x1FU);
    db_destroy(machine);
}

static void boot_security_gate(void) {
    g1_reader reader = {0};
    db_machine *machine = make_boot_machine(&reader);
    /* The retail BIOS arms the checksum at the G1 bus reset and then brings the drive up, so the task
     * file stays readable while the checksum is unarmed or in progress. Only a completed mismatch
     * closes it: every task-file read is then 0xFFFFFFFF and no counter moves. The drive-side
     * 0x70/0x71 exchange does not change the state. */
    machine->gd.sec_armed = 0U;
    machine->gd.sec_state = 0U;
    REQUIRE(boot_byte_at(machine, G1_STATUS) == 0x50U);
    machine->gd.sec_armed = 1U;
    REQUIRE(boot_byte_at(machine, G1_STATUS) == 0x50U);
    machine->gd.sec_state = 3U;
    const uint8_t check[12] = {0x70U, 0x1FU};
    boot_send_packet(machine, check, 0U);
    REQUIRE(boot_wait_ready(machine) == 0x50U);
    const uint8_t request[12] = {0x71U, 0x1FU};
    boot_send_packet(machine, request, 0U);
    uint8_t stream[512], payload[64];
    const unsigned length = boot_collect(machine, stream, sizeof(stream));
    REQUIRE(extract_security(stream, length, payload, sizeof(payload)) == 43U);
    REQUIRE(payload[0] == 0x1FU);
    REQUIRE(machine->gd.sec_state == 3U);
    machine->gd.sec_state = 2U;
    machine->gd.sec_failed = 1U;
    const uint32_t reads = machine->counters.g1_reads;
    REQUIRE(boot_byte_at(machine, G1_STATUS) == 0xFFU);
    REQUIRE(machine->counters.g1_reads == reads);
    db_destroy(machine);
}

static void dma_transfer(void) {
    g1_reader reader = {0};
    db_machine *machine = make_boot_machine(&reader);
    REQUIRE(db_set_sector_reader(machine, read_sector, &reader, &dma_layout) == DB_OK);
    machine->gd.sec_state = 3U;
    const uint32_t destination = UINT32_C(0x8C020000);
    const uint32_t bytes = 17U * DB_SECTOR_USER_BYTES;
    boot_write_long(machine, G1_DMA_APRO, UINT32_C(0x8843407F));
    boot_write_long(machine, G1_DMA_GDRC, UINT32_C(0x00001001));
    boot_write_long(machine, G1_DMA_STAR, destination);
    boot_write_long(machine, G1_DMA_LEN, bytes);
    boot_write_long(machine, G1_DMA_DIR, 1U);
    boot_write_long(machine, G1_DMA_EN, 1U);
    uint8_t packet[12];
    read_packet(packet, 0x20U, 150U, 17U);
    boot_send_packet(machine, packet, 0U);
    REQUIRE((boot_byte_at(machine, G1_ALTSTATUS) & G1_BUSY) != 0U);
    for (unsigned i = 0U; i < 8U; ++i) (void)step_at(machine, DB_BOOT_RESET_PC, NOP, 0U, 0U);
    REQUIRE(boot_byte_at(machine, G1_ALTSTATUS) == 0x50U);
    REQUIRE(reader.calls == 0U); /* deferred until SB_GDST */
    boot_write_long(machine, G1_DMA_ST, 1U);
    REQUIRE(reader.calls == 17U);
    REQUIRE(machine->counters.dma_starts == 1U && machine->counters.dma_completions == 1U);
    REQUIRE(boot_long_at(machine, G1_DMA_LEND) == bytes);
    REQUIRE(boot_long_at(machine, G1_DMA_STARD) == (destination & UINT32_C(0x1FFFFFE0)) + bytes);
    REQUIRE(boot_long_at(machine, G1_DMA_ST) == 0U);
    REQUIRE(boot_long_at(machine, G1_DMA_EN) == 1U); /* GDEN stays 1 after a normal end */
    REQUIRE((machine->holly.ist & UINT32_C(0x4000)) != 0U);
    const uint8_t *ram = machine->scene_ram + (destination - DB_SCENE_RAM_BASE);
    for (unsigned sector = 0U; sector < 17U; ++sector)
        for (unsigned offset = 0U; offset < DB_SECTOR_USER_BYTES; ++offset)
            REQUIRE(ram[sector * DB_SECTOR_USER_BYTES + offset] ==
                    sector_byte(sector, DB_SECTOR_USER_2048, offset));
    db_destroy(machine);

    /* The same 17-sector count through PIO is refused by the unchanged 16-sector cap. */
    g1_reader pio_reader = {0};
    db_machine *disc = make_machine(&pio_reader);
    REQUIRE(db_set_sector_reader(disc, read_sector, &pio_reader, &dma_layout) == DB_OK);
    read_packet(packet, 0x20U, 150U, 17U);
    expect_failure(disc, packet, 5U, 0x21U);
    REQUIRE(pio_reader.calls == 0U);
    db_destroy(disc);
}

static void dma_destination_errors(void) {
    g1_reader reader = {0};
    db_machine *machine = make_boot_machine(&reader);
    REQUIRE(db_set_sector_reader(machine, read_sector, &reader, &dma_layout) == DB_OK);
    machine->gd.sec_state = 3U;
    uint8_t packet[12];
    read_packet(packet, 0x20U, 150U, 1U);
    /* A destination outside the RAM window: ISTERR bit 12, GDEN cleared, no reader call. */
    boot_write_long(machine, G1_DMA_STAR, UINT32_C(0x8D000000));
    boot_write_long(machine, G1_DMA_LEN, DB_SECTOR_USER_BYTES);
    boot_write_long(machine, G1_DMA_DIR, 1U);
    boot_write_long(machine, G1_DMA_EN, 1U);
    boot_send_packet(machine, packet, 0U);
    for (unsigned i = 0U; i < 8U; ++i) (void)step_at(machine, DB_BOOT_RESET_PC, NOP, 0U, 0U);
    boot_write_long(machine, G1_DMA_ST, 1U);
    REQUIRE((machine->holly.ist_err & (UINT32_C(1) << 12U)) != 0U);
    REQUIRE(boot_long_at(machine, G1_DMA_EN) == 0U);
    REQUIRE(reader.calls == 0U && machine->counters.dma_starts == 0U);
    /* An SB_GDAPRO violation: a narrow valid range excludes the RAM destination. */
    machine->holly.ist_err = 0U;
    machine->scene_ram[0x20000] = 0xA5U;
    boot_write_long(machine, G1_DMA_STAR, UINT32_C(0x8C200000));
    boot_write_long(machine, G1_DMA_LEN, DB_SECTOR_USER_BYTES);
    boot_write_long(machine, G1_DMA_APRO, UINT32_C(0x88434041));
    boot_write_long(machine, G1_DMA_DIR, 1U);
    boot_write_long(machine, G1_DMA_EN, 1U);
    boot_send_packet(machine, packet, 0U);
    for (unsigned i = 0U; i < 8U; ++i) (void)step_at(machine, DB_BOOT_RESET_PC, NOP, 0U, 0U);
    boot_write_long(machine, G1_DMA_ST, 1U);
    REQUIRE((machine->holly.ist_err & (UINT32_C(1) << 13U)) != 0U);
    REQUIRE(boot_long_at(machine, G1_DMA_EN) == 0U);
    REQUIRE(reader.calls == 0U && machine->counters.dma_starts == 0U);
    REQUIRE(machine->scene_ram[0x20000] == 0xA5U);
    db_destroy(machine);
}

/* The completion that clears the 0x8C00B676 license poll (owner evidence 45-POLL-TRACE.md): the
 * retail BIOS drives the SPI task file, polls the alternate status register for BSY/DRQ, and then
 * reads the drive completion flag (Holly ISTEXT bit 0). The ATA status register (G1_STATUS, 0x1F7)
 * is the source clear; the alternate status register (G1_ALT, 0x3F6) is a read-only shadow that must
 * not clear it (ATA-4 §7.7). If an alternate-status read clears the flag, the BIOS poll loses the
 * command completion and never leaves its busy loop.
 *
 * Implementation-aware evidence for the boot-gated drive handshake, not an independent oracle: the
 * license poll (BIOS dispatcher index 1) maps the BIOS work state to busy (return 1) while the
 * request is pending and to 2 (state 3) or 3 (state 4) once the drive completion is consumed. The
 * completion flag proven here is the input the BIOS server consumes to advance that state. */
static void boot_poll_completion(void) {
    static const uint8_t request_status[12] = {0x10U}; /* G1_REQ_STAT: a ten-byte no-disc status */
    g1_reader reader = {0};
    db_machine *machine = make_boot_machine(&reader);
    /* A command in flight: BSY is set and no completion flag is latched, so the poll stays busy. */
    boot_send_packet(machine, request_status, 0U);
    REQUIRE((boot_byte_at(machine, G1_ALTSTATUS) & G1_BUSY) != 0U);
    REQUIRE((machine->holly.ist_ext & UINT32_C(1)) == 0U);
    puts("CONTROL boot-gd-poll-busy return=1");
    /* The command completes at the tick and latches the completion flag. */
    for (unsigned i = 0U; i < 16U && (machine->holly.ist_ext & UINT32_C(1)) == 0U; ++i)
        (void)step_at(machine, DB_BOOT_RESET_PC, NOP, 0U, 0U);
    REQUIRE((machine->holly.ist_ext & UINT32_C(1)) != 0U);
    /* The BIOS polling path: an alternate-status read is not the source clear, so the completion
     * survives and the poll can read 2 (or 3). */
    REQUIRE((boot_byte_at(machine, G1_ALTSTATUS) & G1_BUSY) == 0U);
    REQUIRE((machine->holly.ist_ext & UINT32_C(1)) != 0U);
    puts("CONTROL boot-gd-poll-cleared return=2 altstatus-keeps-completion");
    /* The status register is the source clear. */
    (void)boot_byte_at(machine, G1_STATUS);
    REQUIRE((machine->holly.ist_ext & UINT32_C(1)) == 0U);
    puts("CONTROL boot-gd-status-clears-completion verified");
    db_destroy(machine);
}

static void boot_probe_accessors(void) {
    /* The phase ordinals are the private g1_phase enum values, not the G1_BUSY status bit 0x80. */
    enum { PHASE_BUSY = 2, PHASE_DATA_IN = 3 };
    g1_reader reader = {0};
    db_machine *machine = make_boot_machine(&reader);
    /* G1_REQ_STAT with a ten-byte allocation length (packet[4]) reaches the data phase: a zero
     * length would leave the drive in G1_IDLE. This exercises the accessors with a well-formed reply
     * and does not claim the measured INIT packet, which boot_init_data_phase uses. */
    const uint8_t request_status[12] = {0x10U, 0U, 0U, 0U, 10U};
    boot_send_packet(machine, request_status, 0U);
    REQUIRE(db_gd_probe_packet_size(machine) == 12U);
    REQUIRE(db_gd_probe_packet_word(machine, 0U) == 0x10U);
    REQUIRE(db_gd_probe_packet_word(machine, 12U) == 0xFFFFFFFFU); /* out of range reads as all ones */
    REQUIRE(db_gd_probe_phase(machine) == PHASE_BUSY);
    REQUIRE(db_gd_probe_status(machine) == 0xD0U);
    puts("CONTROL boot-gd-probe-packet packet_size=12 word0=0x10 phase=busy status=0xD0");
    for (unsigned i = 0U; i < 8U; ++i) (void)step_at(machine, DB_BOOT_RESET_PC, NOP, 0U, 0U);
    REQUIRE(db_gd_probe_phase(machine) == PHASE_DATA_IN);
    REQUIRE(db_gd_probe_status(machine) == 0x58U); /* DRQ set, BSY and ERR clear */
    puts("CONTROL boot-gd-probe-data-phase status=0x58 drq-set bsy-clear err-clear");
    db_destroy(machine);
}

/* The boot drive names its identifier and revision in the mode reply, and a PIO data-in transfer raises
 * its own completion after the last word, not before. */
static void boot_mode_identity(void) {
    static const uint8_t slice[12] = {0x11U, 0U, 18U, 0U, 8U};
    g1_reader reader = {0};
    db_machine *machine = make_boot_machine(&reader);
    boot_send_packet(machine, slice, 8U);
    REQUIRE((boot_wait_ready(machine) & G1_DRQ) != 0U);
    (void)boot_byte_at(machine, G1_STATUS);
    uint8_t reply[8];
    for (unsigned i = 0U; i < 8U; i += 2U) {
        REQUIRE((machine->holly.ist_ext & UINT32_C(1)) == 0U);
        const uint16_t word = boot_data_word(machine);
        reply[i] = (uint8_t)word;
        reply[i + 1U] = (uint8_t)(word >> 8U);
    }
    REQUIRE(memcmp(reply, "Rev 6.42", sizeof(reply)) == 0);
    REQUIRE((machine->holly.ist_ext & UINT32_C(1)) != 0U);
    (void)boot_byte_at(machine, G1_STATUS);
    REQUIRE((machine->holly.ist_ext & UINT32_C(1)) == 0U);
    puts("CONTROL boot-gd-mode-identity verified");
    db_destroy(machine);
}

void test_gd_g1(void) {
    boot_mode_identity();
    boot_probe_accessors();
    boot_poll_completion();
    metadata();
    ata_commands();
    boot_profile_tick();
    spi_extended();
    boot_security_gate();
    dma_transfer();
    dma_destination_errors();
    read_modes();
    read_failures();
    reset_paths();
    profile_and_peek();
    const unsigned budgets[] = {1U, 2U, 7U, 20U};
    for (int read = 0; read <= 1; ++read) {
        const db_snapshot whole = timed_packet(20U, read);
        for (unsigned i = 0U; i < sizeof(budgets) / sizeof(budgets[0]); ++i) {
            const db_snapshot split = timed_packet(budgets[i], read);
            REQUIRE(memcmp(whole.gpr, split.gpr, sizeof(whole.gpr)) == 0);
            REQUIRE(whole.pc == split.pc && whole.retired == split.retired &&
                    whole.loaded == split.loaded && whole.t == split.t &&
                    whole.pending_branch == split.pending_branch && whole.branch_target == split.branch_target);
        }
    }
    (void)puts("PASS: gd_g1 metadata, data, sense, lifecycle and split budgets");
}
