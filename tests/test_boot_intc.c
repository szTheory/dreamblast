/* Same-source private boundary probe for the boot profile's Holly INTC window: the boot chain's own
 * IML/SPG stores reach the Holly model through boot_lookup, and a masked source is never delivered.
 * It includes the Core source so it can read the hidden Holly masks and the probe counters directly;
 * it is an implementation-aware regression and atomicity check of this Core, not an independent
 * oracle.
 *
 * It proves: a boot-profile guest store to 0xA05F6910 sets IML2NRM bit 3; the guest SPG stores start
 * the schedule; with every mask zero a driven vblank latches ISTNRM bit 3 but writes no INTEVT, leaves
 * the PC outside VBR+0x600 and increments no interrupt counter; with only IML2NRM bit 3 set the source
 * delivers at IRL 2 / INTEVT 0x3A0 and the exception enters at VBR+0x600; with only IML4NRM bit 3 set
 * the same source delivers at IRL 4 / INTEVT 0x360 (the mask is per level); and a level-6 source wins
 * over a level-2 source. */
#include "../src/dreamblast.c"
#include <stdio.h>
#include <string.h>
#include "../src/db_cpu.c"
#include "../src/db_fpu.c"
#include "../src/db_holly.c"
#include "../src/db_gd_sys.c"
#include "../src/db_gd_g1.c"
#include "../src/db_boot.c"
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

#define BOOT_ENTRY DB_BOOT_RESET_PC

static uint8_t bios[DB_BIOS_BYTES];
static uint8_t flash[DB_FLASH_BYTES];

static void put_words(uint8_t *image, uint32_t word_offset, const uint16_t *words, size_t count) {
    for (size_t i = 0U; i < count; ++i) {
        const size_t at = (size_t)(word_offset + (uint32_t)i) * 2U;
        image[at] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        image[at + 1U] = (uint8_t)(words[i] >> 8U);
    }
}

/* Words 0-11 store IML2NRM bit 3, SPG_VBLANK_INT and SPG_LOAD through 0xA05F69xx/0xA05F80xx; words
 * 12-19 are NOPs; words 20-31 hold the literals. 0xA05F6910 is the P1 form of 0x005F6910. */
static const uint16_t intc_program[32] = {
    UINT16_C(0xD109), UINT16_C(0x0009), UINT16_C(0xD209), UINT16_C(0x2122),
    UINT16_C(0xD309), UINT16_C(0x0009), UINT16_C(0xD409), UINT16_C(0x2342),
    UINT16_C(0xD509), UINT16_C(0x0009), UINT16_C(0xD609), UINT16_C(0x2562),
    UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009),
    UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009),
    UINT16_C(0x6910), UINT16_C(0xA05F), /* 0xA05F6910: IML2NRM */
    UINT16_C(0x0008), UINT16_C(0x0000), /* 8: bit 3, vblank in */
    UINT16_C(0x80CC), UINT16_C(0xA05F), /* 0xA05F80CC: SPG_VBLANK_INT */
    UINT16_C(0x0000), UINT16_C(0x0001), /* in line 0, out line 1 */
    UINT16_C(0x80D8), UINT16_C(0xA05F), /* 0xA05F80D8: SPG_LOAD */
    UINT16_C(0x0000), UINT16_C(0x020C)  /* vcount 524, hcount 0 */
};

/* A boot machine whose ROM holds the program at word 0 and the interrupt handler word 0xFFFF at
 * VBR + 0x600 (the boot VBR is zero). */
static int prepare_intc(db_machine **out) {
    static const uint16_t handler[1] = {UINT16_C(0xFFFF)};
    memset(bios, 0, sizeof bios);
    memset(flash, 0, sizeof flash);
    put_words(bios, 0U, intc_program, sizeof intc_program / sizeof intc_program[0]);
    put_words(bios, 0x600U / 2U, handler, 1U);
    *out = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, out) != DB_OK) return 0;
    if (db_set_firmware(*out, bios, flash) != DB_OK) {
        db_destroy(*out);
        *out = NULL;
        return 0;
    }
    return 1;
}

typedef struct { unsigned calls; } intc_reader;

/* A 32-sector data track so a one-sector DMA read is inside one track. */
static const db_disc_layout intc_layout = {1U, {{1U, 0U, 32U, 1U}}};

static db_sector_status intc_read_sector(void *context, uint32_t lba, db_sector_form form,
                                         uint8_t *out, size_t capacity) {
    intc_reader *reader = context;
    (void)lba;
    ++reader->calls;
    const size_t size = form == DB_SECTOR_USER_2048 ? DB_SECTOR_USER_BYTES : DB_SECTOR_RAW_BYTES;
    if (capacity < size) return DB_SECTOR_IO_ERROR;
    memset(out, 0x5A, size);
    return DB_SECTOR_OK;
}

/* A boot machine with a sector reader attached and the task file unlocked. */
static int prepare_gd(db_machine **out, intc_reader *reader) {
    CHECK(prepare_intc(out));
    reader->calls = 0U;
    CHECK(db_set_sector_reader(*out, intc_read_sector, reader, &intc_layout) == DB_OK);
    (*out)->gd.sec_state = 3U;
    return 0;
}

/* A 12-byte SPI packet through the task file, then the command tick. */
static void send_packet(db_machine *machine, const uint8_t packet[12]) {
    db_gd_drive_write(machine, G1_BASE + G1_COUNT_LO, 12U);
    db_gd_drive_write(machine, G1_BASE + G1_COUNT_HI, 0U);
    db_gd_drive_write(machine, G1_BASE + G1_STATUS, 0xA0U);
    for (unsigned i = 0U; i < 12U; i += 2U)
        db_gd_drive_write(machine, G1_BASE + G1_DATA, (uint32_t)packet[i] | ((uint32_t)packet[i + 1U] << 8U));
    db_gd_drive_tick(machine);
}

/* One 2048-byte user-sector DMA read into 0x8C001000 (the register field masks to 0x0C001000). */
static void start_dma(db_machine *machine) {
    machine->gd.dma.pending = 1U;
    machine->gd.dma.fad = 150U; /* lba 0 */
    machine->gd.dma.count = 1U;
    machine->gd.dma.form = (uint32_t)DB_SECTOR_USER_2048;
    db_gd_dma_write(machine, DB_GD_DMA_STAR, UINT32_C(0x8c001000));
    db_gd_dma_write(machine, DB_GD_DMA_LEN, 2048U);
    db_gd_dma_write(machine, DB_GD_DMA_DIR, 1U);
    db_gd_dma_write(machine, DB_GD_DMA_EN, 1U);
    db_gd_dma_write(machine, DB_GD_DMA_ST, 1U);
}

static int test_store_and_masked(void) {
    db_machine *machine = NULL;
    db_run_result result;
    uint32_t index = 0U;
    CHECK(prepare_intc(&machine));
    CHECK(boot_resolve(machine, UINT32_C(0xa05f6910), 4U, &index) == DB_MEMORY_BOOT);
    CHECK(DB_BOOT_WINDOW(index) == DB_BOOT_WINDOW_INTC && DB_BOOT_OFFSET(index) == 3U);
    /* Words 0-3: the literal loads and the IML2NRM store. The store reached the model, not a same-source call. */
    CHECK(db_run(machine, 4U, &result) == DB_OK && result.retired == 4U && result.stop == DB_STOP_BUDGET);
    CHECK(machine->holly.iml[0] == UINT32_C(8));
    puts("CONTROL boot-intc-store verified");
    /* Mask the source again, enable interrupts and let the guest SPG stores drive one vblank. */
    machine->holly.iml[0] = 0U;
    machine->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    CHECK(db_run(machine, 9U, &result) == DB_OK && result.retired == 9U && result.stop == DB_STOP_BUDGET);
    CHECK((machine->holly.ist & UINT32_C(8)) != 0U);
    CHECK(machine->intevt == 0U && machine->counters.interrupts[0] == 0U &&
          machine->counters.interrupts[1] == 0U && machine->counters.interrupts[2] == 0U);
    CHECK(machine->state.pc == BOOT_ENTRY + 26U); /* word 13, not VBR + 0x600 */
    puts("CONTROL boot-intc-masked-source verified");
    db_destroy(machine);
    return 0;
}

static int test_gd_command(void) {
    static const uint8_t packet[12] = {0x00}; /* TEST UNIT: completes at the tick */
    db_machine *machine = NULL;
    intc_reader reader = {0};
    db_run_result result;
    CHECK(prepare_gd(&machine, &reader) == 0);
    send_packet(machine, packet);
    CHECK((machine->holly.ist_ext & UINT32_C(1)) != 0U);
    /* The mask is clear: the latched source is not delivered. */
    machine->holly.wake = 0U;
    machine->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(machine->intevt == 0U && machine->counters.interrupts[2] == 0U);
    puts("CONTROL boot-intc-gd-command-masked verified");
    db_destroy(machine);

    CHECK(prepare_gd(&machine, &reader) == 0);
    send_packet(machine, packet);
    machine->holly.iml_ext[0] = UINT32_C(1); /* IML2EXT bit 0 */
    machine->holly.wake = 0U;
    machine->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(machine->intevt == UINT32_C(0x3a0) && machine->counters.interrupts[2] == 1U);
    CHECK(machine->state.pc == machine->vbr + UINT32_C(0x600));
    puts("CONTROL boot-intc-gd-command-level2 verified");
    db_destroy(machine);

    /* A guest status read is the source clear. */
    CHECK(prepare_gd(&machine, &reader) == 0);
    send_packet(machine, packet);
    CHECK((machine->holly.ist_ext & UINT32_C(1)) != 0U);
    (void)db_gd_drive_read(machine, G1_BASE + G1_STATUS);
    CHECK((machine->holly.ist_ext & UINT32_C(1)) == 0U);
    puts("CONTROL boot-intc-gd-command-clear verified");
    db_destroy(machine);
    return 0;
}

typedef struct { uint32_t address, value; uint16_t store; } intc_store;

/* Builds a store program: each entry loads its address and value from a literal at word 256+ and
 * stores with the given opcode (0x2122 long, 0x2121 word, 0x2120 byte). Words up to 255 are NOPs. */
static void build_stores(uint16_t *program, const intc_store *stores, size_t count) {
    size_t w = 0U;
    for (size_t i = 0U; i < count; ++i) {
        const uint32_t addr_word = 256U + (uint32_t)(i * 4U);
        const uint32_t disp_addr = (addr_word - (uint32_t)(w + 2U)) / 2U;
        program[w++] = (uint16_t)(UINT16_C(0xD100) | (uint16_t)disp_addr);
        program[w++] = UINT16_C(0x0009);
        const uint32_t disp_val = (addr_word + 2U - (uint32_t)(w + 2U)) / 2U;
        program[w++] = (uint16_t)(UINT16_C(0xD200) | (uint16_t)disp_val);
        program[w++] = stores[i].store;
        program[w++] = UINT16_C(0x0009);
        program[w++] = UINT16_C(0x0009);
    }
    for (size_t i = w; i < 256U; ++i) program[i] = UINT16_C(0x0009);
    for (size_t i = 0U; i < count; ++i) {
        program[256U + i * 4U] = (uint16_t)(stores[i].address & 0xffffU);
        program[256U + i * 4U + 1U] = (uint16_t)(stores[i].address >> 16U);
        program[256U + i * 4U + 2U] = (uint16_t)(stores[i].value & 0xffffU);
        program[256U + i * 4U + 3U] = (uint16_t)(stores[i].value >> 16U);
    }
}

static int prepare_tmu(db_machine **out, const intc_store *stores, size_t count) {
    static uint16_t program[512];
    static const uint16_t handler[1] = {UINT16_C(0xFFFF)};
    build_stores(program, stores, count);
    memset(bios, 0, sizeof bios);
    memset(flash, 0, sizeof flash);
    put_words(bios, 0U, program, 256U + count * 4U);
    put_words(bios, 0x600U / 2U, handler, 1U);
    *out = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, out) != DB_OK) return 0;
    if (db_set_firmware(*out, bios, flash) != DB_OK) {
        db_destroy(*out);
        *out = NULL;
        return 0;
    }
    (*out)->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    return 1;
}

/* The BIOS's first wait is a SLEEP loop: a source enabled through the boot windows must wake it.
 * TMU0 counts from TCNT0/TCOR0, raises TUNI at INTEVT 0x400 and enters at VBR+0x100; the handler
 * word 0xFFFF ends the run there. This pins the enable -> event -> pending -> mask -> SH-4 wake
 * chain that the owner-local BIOS run exercises. */
/* The boot profile declares a composite video cable: PDTRA bits 9:8 (PB9/PB8) read 3. */
static int test_cable(void) {
    db_machine *machine = NULL;
    db_run_result result;
    unsigned char v[2] = {0, 0};
    CHECK(prepare_tmu(&machine, NULL, 0U));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(db_read_memory(machine, UINT32_C(0xff800030), v, 2U) == DB_OK);
    CHECK((v[1] & 3U) == 3U);
    db_destroy(machine);
    return 0;
}

/* The boot ROM's GPIO self-test drives PB0 low and expects the tied PB1 input to follow, so PDTRA
 * samples pins instead of echoing its latch. PCTRA stays control-only: its high half (0xFF80002E)
 * returns the written control bits, which is why the earlier "wait for 3" read of PCTRA is not the
 * poll the BIOS runs. */
static int test_bsc_gpio(void) {
    static const intc_store stores[] = {
        {UINT32_C(0xff80002c), UINT32_C(0x000a03fb), UINT16_C(0x2122)}, /* PB0 output, PB1 input */
        {UINT32_C(0xff800030), UINT32_C(0x00000002), UINT16_C(0x2122)}  /* PB0 latch low; PB1 follows */
    };
    db_machine *machine = NULL;
    db_run_result result;
    unsigned char v[2] = {0, 0};
    CHECK(prepare_tmu(&machine, stores, 2U));
    CHECK(db_run(machine, 12U, &result) == DB_OK);
    CHECK(db_read_memory(machine, UINT32_C(0xff800030), v, 2U) == DB_OK);
    CHECK((v[0] & 3U) == 0U); /* PB0 drives 0 and the tied PB1 input reads it */
    CHECK(db_read_memory(machine, UINT32_C(0xff80002e), v, 2U) == DB_OK);
    CHECK(v[0] == 0x0aU && v[1] == 0x00U); /* PCTRA high half is control, not a data sample */
    /* The rest of the ROM's loopback self-test, at the register level: 3 -> 3 -> 0 -> 3 -> 3 -> 0. */
    boot_bsc_write(machine, UINT32_C(0x2c), 4U, UINT32_C(0x000a03f8));
    boot_bsc_write(machine, UINT32_C(0x30), 4U, UINT32_C(0x00000003));
    CHECK((boot_bsc_read(machine, UINT32_C(0x30), 2U) & 3U) == 3U);
    boot_bsc_write(machine, UINT32_C(0x2c), 4U, UINT32_C(0x000a03fb));
    CHECK((boot_bsc_read(machine, UINT32_C(0x30), 2U) & 3U) == 3U);
    boot_bsc_write(machine, UINT32_C(0x30), 4U, UINT32_C(0x00000002));
    CHECK((boot_bsc_read(machine, UINT32_C(0x30), 2U) & 3U) == 0U);
    boot_bsc_write(machine, UINT32_C(0x2c), 4U, UINT32_C(0x000a03f8));
    CHECK((boot_bsc_read(machine, UINT32_C(0x30), 2U) & 3U) == 3U);
    boot_bsc_write(machine, UINT32_C(0x2c), 4U, UINT32_C(0x000a03fc));
    CHECK((boot_bsc_read(machine, UINT32_C(0x30), 2U) & 3U) == 3U);
    boot_bsc_write(machine, UINT32_C(0x30), 4U, UINT32_C(0x00000000));
    CHECK((boot_bsc_read(machine, UINT32_C(0x30), 2U) & 3U) == 0U);
    boot_bsc_write(machine, UINT32_C(0x2c), 4U, UINT32_C(0x000a03f0)); /* restore: cable inputs */
    CHECK(((boot_bsc_read(machine, UINT32_C(0x30), 2U) >> 8U) & 3U) == 3U);
    db_destroy(machine);
    return 0;
}

/* The retail BIOS programs the region's interlaced SPG timing (PAL 625 lines x 864 columns); the boot
 * profile takes the value the BIOS writes while the video profile keeps its pinned progressive class. */
static int test_boot_spg_pal(void) {
    static const intc_store stores[] = {
        {UINT32_C(0xa05f80cc), UINT32_C(0x00150136), UINT16_C(0x2122)}, /* SPG_VBLANK_INT */
        {UINT32_C(0xa05f80d8), UINT32_C(0x0270035f), UINT16_C(0x2122)}  /* SPG_LOAD: 624 lines, 864 cols */
    };
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_tmu(&machine, stores, 2U));
    CHECK(db_run(machine, 12U, &result) == DB_OK);
    CHECK(machine->holly.running == 1U && machine->holly.load == UINT32_C(0x0270035f));
    db_destroy(machine);
    return 0;
}

/* The boot Maple window completes the enumeration DMA the BIOS starts: MDST clears and the Maple
 * DMA source (ISTNRM bit 12) latches, so the BIOS's own IML decides delivery. */
static int test_maple(void) {
    static const intc_store stores[] = {
        {UINT32_C(0xa05f6c04), UINT32_C(0x8c002000), UINT16_C(0x2122)}, /* MDSTAR */
        {UINT32_C(0xa05f6c10), 0U, UINT16_C(0x2122)},                   /* MDTSEL */
        {UINT32_C(0xa05f6c14), 1U, UINT16_C(0x2122)},                   /* MDEN */
        {UINT32_C(0xa05f6c18), 1U, UINT16_C(0x2122)}                    /* MDST start */
    };
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_tmu(&machine, stores, sizeof stores / sizeof stores[0]));
    CHECK(db_run(machine, 40U, &result) == DB_OK);
    CHECK(machine->maple_mdstar == UINT32_C(0x8c002000));
    CHECK(machine->maple_mden == 1U);
    CHECK(machine->maple_mdst == 0U);
    CHECK((machine->holly.ist & (UINT32_C(1) << 12U)) != 0U);
    db_destroy(machine);
    return 0;
}

/* The SH-4 INTC ICR is modelled through the boot TMU window: a guest write is stored and read back,
 * so the BIOS's interrupt-mode setup is visible instead of swallowed by the on-chip stub. */
static int test_sh_icr(void) {
    static const intc_store stores[] = {{UINT32_C(0xffd00000), UINT32_C(0x1234), UINT16_C(0x2121)}};
    db_machine *machine = NULL;
    db_run_result result;
    unsigned char bytes[2] = {0, 0};
    CHECK(prepare_tmu(&machine, stores, 1U));
    CHECK(db_run(machine, 20U, &result) == DB_OK);
    CHECK(machine->sh_icr == UINT32_C(0x1234));
    CHECK(db_read_memory(machine, UINT32_C(0xffd00000), bytes, 2U) == DB_OK);
    CHECK(bytes[0] == 0x34U && bytes[1] == 0x12U);
    db_destroy(machine);
    return 0;
}

static int test_tmu0_sleep(void) {
    static const intc_store stores[] = {
        {UINT32_C(0xffd80008), 4U, UINT16_C(0x2122)}, /* TCOR0 */
        {UINT32_C(0xffd8000c), 4U, UINT16_C(0x2122)}, /* TCNT0 */
        {UINT32_C(0xffd80010), UINT32_C(0x0020), UINT16_C(0x2121)}, /* TCR0: UNIE, /16 */
        {UINT32_C(0xffd00004), UINT32_C(0xf000), UINT16_C(0x2121)}, /* IPRA: TMU0 priority 15 */
        {UINT32_C(0xffd80004), UINT32_C(0x0001), UINT16_C(0x2120)}  /* TSTR: STR0 */
    };
    static uint16_t program[512];
    static const uint16_t handler[1] = {UINT16_C(0xFFFF)};
    db_machine *machine = NULL;
    db_run_result result;
    build_stores(program, stores, sizeof stores / sizeof stores[0]);
    const size_t w = (sizeof stores / sizeof stores[0]) * 6U;
    program[w] = UINT16_C(0x001b);      /* SLEEP */
    program[w + 1U] = UINT16_C(0xaffe); /* BRA to itself */
    program[w + 2U] = UINT16_C(0x0009);
    memset(bios, 0, sizeof bios);
    memset(flash, 0, sizeof flash);
    put_words(bios, 0U, program, 256U + (sizeof stores / sizeof stores[0]) * 4U);
    put_words(bios, 0x100U / 2U, handler, 1U);
    CHECK(db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK);
    CHECK(db_set_firmware(machine, bios, flash) == DB_OK);
    machine->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    CHECK(db_run(machine, 600U, &result) == DB_OK);
    CHECK(machine->intevt == UINT32_C(0x400));
    CHECK(machine->state.pc == machine->vbr + UINT32_C(0x600));
    db_destroy(machine);
    return 0;
}

static int test_tmu1(void) {
    static const intc_store stores[] = {
        {UINT32_C(0xffd80014), 2U, UINT16_C(0x2122)}, /* TCOR1 */
        {UINT32_C(0xffd80018), 2U, UINT16_C(0x2122)}, /* TCNT1 */
        {UINT32_C(0xffd8001c), UINT32_C(0x0020), UINT16_C(0x2121)}, /* TCR1: UNIE, /16 */
        {UINT32_C(0xffd00004), UINT32_C(0x0100), UINT16_C(0x2121)}, /* IPRA: TMU1 priority 1 */
        {UINT32_C(0xffd80004), UINT32_C(0x0002), UINT16_C(0x2120)}  /* TSTR: STR1 */
    };
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_tmu(&machine, stores, sizeof stores / sizeof stores[0]));
    CHECK(db_run(machine, 30U, &result) == DB_OK && result.retired == 30U);
    CHECK(machine->tmu1_tcor == 2U && machine->tmu1_tcnt == 2U && machine->tmu1_tcr == UINT32_C(0x20));
    CHECK(machine->tmu_ipra == UINT32_C(0x100) && machine->tmu_str1 == 1U);
    CHECK(db_run(machine, 66U, &result) == DB_OK);
    CHECK(machine->intevt == UINT32_C(0x420));
    CHECK(machine->state.pc == machine->vbr + UINT32_C(0x600));
    puts("CONTROL boot-intc-tmu1 verified");
    db_destroy(machine);
    return 0;
}

static int test_tmu2(void) {
    static const intc_store stores[] = {
        {UINT32_C(0xffd80020), 2U, UINT16_C(0x2122)}, /* TCOR2 */
        {UINT32_C(0xffd80024), 2U, UINT16_C(0x2122)}, /* TCNT2 */
        {UINT32_C(0xffd80028), UINT32_C(0x0020), UINT16_C(0x2121)}, /* TCR2: UNIE, /16 */
        {UINT32_C(0xffd00004), UINT32_C(0x0010), UINT16_C(0x2121)}, /* IPRA: TMU2 priority 1 */
        {UINT32_C(0xffd80004), UINT32_C(0x0004), UINT16_C(0x2120)}  /* TSTR: STR2 */
    };
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_tmu(&machine, stores, sizeof stores / sizeof stores[0]));
    CHECK(db_run(machine, 30U, &result) == DB_OK && result.retired == 30U);
    CHECK(machine->tmu2_tcor == 2U && machine->tmu2_tcnt == 2U && machine->tmu2_tcr == UINT32_C(0x20));
    CHECK(machine->tmu_ipra == UINT32_C(0x10) && machine->tmu_str2 == 1U);
    CHECK(db_run(machine, 66U, &result) == DB_OK);
    CHECK(machine->intevt == UINT32_C(0x440));
    CHECK(machine->state.pc == machine->vbr + UINT32_C(0x600));
    puts("CONTROL boot-intc-tmu2 verified");
    db_destroy(machine);
    return 0;
}

static int test_tcnt0_read(void) {
    db_machine *machine = NULL;
    db_run_result result;
    uint32_t index = 0U;
    CHECK(prepare_intc(&machine));
    machine->tmu_str0 = 1U;
    machine->tmu_tcr = 0U;
    machine->tmu_tcnt = 100U;
    machine->tmu_anchor = 0U;
    machine->tmu_armed = 0U;
    machine->tmu_wake = UINT64_MAX;
    CHECK(db_run(machine, 16U, &result) == DB_OK && result.retired == 16U);
    CHECK(boot_resolve(machine, UINT32_C(0xffd8000c), 4U, &index) == DB_MEMORY_BOOT);
    CHECK(DB_BOOT_WINDOW(index) == DB_BOOT_WINDOW_TMU && DB_BOOT_OFFSET(index) == DB_TMU_TCNT0);
    const uint32_t count = guest_read(machine, DB_MEMORY_BOOT, UINT32_C(0xffd8000c), 4U, (int)index);
    CHECK(count == tmu_count(machine, machine->state.retired));
    CHECK(count == 99U); /* 100 - 16/16: the model value, not 0 */
    puts("CONTROL boot-intc-tcnt0-read verified");
    db_destroy(machine);
    return 0;
}

static int test_gd_dma(void) {
    db_machine *machine = NULL;
    intc_reader reader = {0};
    db_run_result result;
    CHECK(prepare_gd(&machine, &reader) == 0);
    start_dma(machine);
    CHECK(reader.calls == 1U);
    CHECK((machine->holly.ist & UINT32_C(0x4000)) != 0U);
    CHECK(machine->scene_ram[0x1000] == 0x5AU);
    /* The mask is clear: the latched source is not delivered. */
    machine->holly.wake = 0U;
    machine->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(machine->intevt == 0U && machine->counters.interrupts[2] == 0U);
    puts("CONTROL boot-intc-gd-dma-masked verified");
    db_destroy(machine);

    CHECK(prepare_gd(&machine, &reader) == 0);
    start_dma(machine);
    machine->holly.iml[0] = UINT32_C(1) << 14U; /* IML2NRM bit 14 */
    machine->holly.wake = 0U;
    machine->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(machine->intevt == UINT32_C(0x3a0) && machine->counters.interrupts[2] == 1U);
    CHECK(machine->state.pc == machine->vbr + UINT32_C(0x600));
    puts("CONTROL boot-intc-gd-dma-level2 verified");
    db_destroy(machine);
    return 0;
}

static int dmac_store(db_machine *machine, uint32_t address, uint32_t value) {
    uint32_t index = 0U;
    db_stop fault = DB_STOP_STORE_FAULT;
    if (boot_resolve(machine, address, 4U, &index) != DB_MEMORY_BOOT) return 0;
    if (DB_BOOT_WINDOW(index) != DB_BOOT_WINDOW_DMAC) return 0;
    return boot_write(machine, address, 4U, (int)index, value, &fault);
}

static uint32_t dmac_load(db_machine *machine, uint32_t address) {
    uint32_t index = 0U;
    if (boot_resolve(machine, address, 4U, &index) != DB_MEMORY_BOOT) return UINT32_MAX;
    return boot_read(machine, address, 4U, (int)index);
}

static int dmac_store16(db_machine *machine, uint32_t address, uint32_t value) {
    uint32_t index = 0U;
    db_stop fault = DB_STOP_BUDGET;
    if (boot_resolve(machine, address, 2U, &index) != DB_MEMORY_BOOT) return 0;
    if (DB_BOOT_WINDOW(index) != DB_BOOT_WINDOW_DMAC) return 0;
    return boot_write(machine, address, 2U, (int)index, value, &fault);
}

static int test_dmac(void) {
    db_machine *machine = NULL;
    uint32_t index = 0U;
    CHECK(prepare_intc(&machine));
    CHECK(boot_resolve(machine, UINT32_C(0xffa0001c), 4U, &index) == DB_MEMORY_BOOT);
    CHECK(DB_BOOT_WINDOW(index) == DB_BOOT_WINDOW_DMAC && DB_BOOT_OFFSET(index) == UINT32_C(0x1c));
    /* The boot chain writes CHCR as 16-bit halves and expects the masked read-back: 0xA510 reads 0x10. */
    CHECK(dmac_store16(machine, UINT32_C(0xffa0001c), UINT32_C(0xa510)) == 1);
    CHECK(dmac_load(machine, UINT32_C(0xffa0001c)) == UINT32_C(0x10));
    for (uint32_t i = 0U; i < 4U; ++i) machine->scene_ram[0x2000U + i] = (uint8_t)(0x10U + i);
    CHECK(dmac_store(machine, UINT32_C(0xffa00010), UINT32_C(0x8c002000)) == 1); /* SAR1 */
    CHECK(dmac_store(machine, UINT32_C(0xffa00014), UINT32_C(0x8c003000)) == 1); /* DAR1 */
    CHECK(dmac_store(machine, UINT32_C(0xffa00018), 4U) == 1); /* DMATCR1: four byte units */
    CHECK(dmac_store(machine, UINT32_C(0xffa0001c), 1U) == 1); /* CHCR1: DE set, TE clear */
    CHECK(dmac_load(machine, UINT32_C(0xffa00018)) == 0U);
    CHECK((dmac_load(machine, UINT32_C(0xffa0001c)) & UINT32_C(3)) == UINT32_C(2));
    for (uint32_t i = 0U; i < 4U; ++i) CHECK(machine->scene_ram[0x3000U + i] == (uint8_t)(0x10U + i));
    puts("CONTROL boot-intc-dmac-complete verified");
    /* A count over the 64 KiB cap completes with TE set and DMATCR zero but moves nothing. */
    machine->scene_ram[0x4000] = 0x7EU;
    CHECK(dmac_store(machine, UINT32_C(0xffa00010), UINT32_C(0x8c002000)) == 1);
    CHECK(dmac_store(machine, UINT32_C(0xffa00014), UINT32_C(0x8c004000)) == 1);
    CHECK(dmac_store(machine, UINT32_C(0xffa00018), 65537U) == 1);
    CHECK(dmac_store(machine, UINT32_C(0xffa0001c), 1U) == 1);
    CHECK(dmac_load(machine, UINT32_C(0xffa00018)) == 0U);
    CHECK((dmac_load(machine, UINT32_C(0xffa0001c)) & UINT32_C(3)) == UINT32_C(2));
    CHECK(machine->scene_ram[0x4000] == 0x7EU);
    puts("CONTROL boot-intc-dmac-cap verified");
    db_destroy(machine);
    return 0;
}

/* Latch the vblank source, set the masks, enable interrupts and step once: the exception enters at
 * VBR + 0x600 and the handler word 0xFFFF ends the run with the PC still there. */
static int deliver(uint32_t iml2, uint32_t iml4, uint32_t iml6, uint32_t intevt, int counter,
                   const char *control) {
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_intc(&machine));
    machine->holly.ist = UINT32_C(8);
    machine->holly.iml[0] = iml2;
    machine->holly.iml[1] = iml4;
    machine->holly.iml[2] = iml6;
    machine->holly.wake = 0U;
    machine->sr &= ~(DB_SR_BL | UINT32_C(0xf0));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(machine->intevt == intevt);
    CHECK(machine->counters.interrupts[counter] == 1U);
    CHECK(machine->state.pc == machine->vbr + UINT32_C(0x600));
    puts(control);
    db_destroy(machine);
    return 0;
}

/* The boot bus reads and writes TRA, EXPEVT and INTEVT from the machine, not from the on-chip stub row:
 * a guest interrupt handler that reads INTEVT must see the delivered code. */
static int test_event_registers(void) {
    static const uint16_t program[3] = {UINT16_C(0x6112), UINT16_C(0x6432), UINT16_C(0x2562)};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_intc(&machine));
    put_words(bios, 0U, program, 3U);
    CHECK(db_set_firmware(machine, bios, flash) == DB_OK);
    machine->intevt = UINT32_C(0x320);
    machine->expevt = UINT32_C(0x160);
    machine->state.gpr[1] = UINT32_C(0xff000028);
    machine->state.gpr[3] = UINT32_C(0xff000024);
    machine->state.gpr[5] = UINT32_C(0xff000020);
    machine->state.gpr[6] = UINT32_C(0x44);
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U);
    CHECK(machine->state.gpr[1] == UINT32_C(0x320) && machine->state.gpr[4] == UINT32_C(0x160));
    CHECK(machine->tra == UINT32_C(0x44));
    puts("CONTROL boot-intc-event-registers verified");
    db_destroy(machine);
    return 0;
}

int main(void) {
    if (test_event_registers() != 0) return 1;
    if (test_store_and_masked() != 0) return 1;
    if (test_gd_command() != 0) return 1;
    if (test_gd_dma() != 0) return 1;
    if (test_cable() != 0) return 1;
    if (test_bsc_gpio() != 0) return 1;
    if (test_boot_spg_pal() != 0) return 1;
    if (test_maple() != 0) return 1;
    if (test_sh_icr() != 0) return 1;
    if (test_tmu0_sleep() != 0) return 1;
    if (test_tmu1() != 0) return 1;
    if (test_tmu2() != 0) return 1;
    if (test_tcnt0_read() != 0) return 1;
    if (test_dmac() != 0) return 1;
    if (deliver(UINT32_C(8), 0U, 0U, UINT32_C(0x3a0), 2, "CONTROL boot-intc-level2 verified") != 0) return 1;
    if (deliver(0U, UINT32_C(8), 0U, UINT32_C(0x360), 1, "CONTROL boot-intc-level4 verified") != 0) return 1;
    if (deliver(UINT32_C(8), 0U, UINT32_C(8), UINT32_C(0x320), 0, "CONTROL boot-intc-priority verified") != 0) return 1;
    puts("PASS: boot_intc controls=16");
    return 0;
}
