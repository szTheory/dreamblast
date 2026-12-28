/* Same-source private boundary probe for the boot profile's PVR, store-queue and TA windows: the
 * display registers latch, every PVR-range write is counted and recorded, an unknown offset is never
 * dropped, a Holly SPG word still reaches Holly, and a PREF drain to the TA FIFO is sunk while a
 * drain to ROM or flash still store-faults. It includes the Core source so it can read the hidden
 * pvr_fb_* fields and the probe counters directly; it is an implementation-aware regression and
 * atomicity check of this Core, not an independent oracle. */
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

static uint8_t bios[DB_BIOS_BYTES];
static uint8_t flash[DB_FLASH_BYTES];

static void put_words(uint8_t *image, uint32_t word_offset, const uint16_t *words, size_t count) {
    for (size_t i = 0U; i < count; ++i) {
        const size_t at = (size_t)(word_offset + (uint32_t)i) * 2U;
        image[at] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        image[at + 1U] = (uint8_t)(words[i] >> 8U);
    }
}

static int prepare_boot(db_machine **out) {
    memset(bios, 0, sizeof bios);
    memset(flash, 0, sizeof flash);
    *out = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, out) != DB_OK) return 0;
    if (db_set_firmware(*out, bios, flash) != DB_OK) {
        db_destroy(*out);
        *out = NULL;
        return 0;
    }
    return 1;
}

static int boot_store(db_machine *machine, uint32_t address, unsigned width, uint32_t value) {
    uint32_t index = 0U;
    db_stop fault = DB_STOP_BUDGET;
    if (boot_resolve(machine, address, width, &index) != DB_MEMORY_BOOT) return 0;
    return boot_write(machine, address, width, (int)index, value, &fault);
}

static uint32_t boot_load(db_machine *machine, uint32_t address, unsigned width) {
    uint32_t index = 0U;
    if (boot_resolve(machine, address, width, &index) != DB_MEMORY_BOOT) return UINT32_MAX;
    return boot_read(machine, address, width, (int)index);
}

static uint32_t read_word(db_machine *machine, uint32_t address) {
    uint8_t bytes[4] = {0U, 0U, 0U, 0U};
    CHECK(db_read_memory(machine, address, bytes, sizeof bytes) == DB_OK);
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) |
        ((uint32_t)bytes[3] << 24U);
}

typedef struct { uint32_t address, value; uint16_t store; } pvr_store;

/* Builds a store program: each entry loads its address and value from a literal at word 256+ and
 * stores with the given opcode (0x2122 long, 0x2121 word, 0x2120 byte). */
static void build_stores(uint16_t *program, const pvr_store *stores, size_t count) {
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

static int prepare_program(db_machine **out, const pvr_store *stores, size_t count) {
    static uint16_t program[512];
    build_stores(program, stores, count);
    memset(bios, 0, sizeof bios);
    memset(flash, 0, sizeof flash);
    put_words(bios, 0U, program, 256U + count * 4U);
    *out = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, out) != DB_OK) return 0;
    if (db_set_firmware(*out, bios, flash) != DB_OK) {
        db_destroy(*out);
        *out = NULL;
        return 0;
    }
    return 1;
}

/* A boot guest stores the four display registers; they latch, read back and count. */
static int test_display_latch(void) {
    static const pvr_store stores[] = {
        {UINT32_C(0xa05f8044), UINT32_C(0x0000000d), UINT16_C(0x2122)}, /* FB_R_CTRL */
        {UINT32_C(0xa05f8050), UINT32_C(0x00200000), UINT16_C(0x2122)}, /* FB_R_SOF1 */
        {UINT32_C(0xa05f805c), UINT32_C(0x00077e7f), UINT16_C(0x2122)}  /* FB_R_SIZE */
    };
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_program(&machine, stores, sizeof stores / sizeof stores[0]));
    CHECK(db_run(machine, 24U, &result) == DB_OK && result.retired == 24U);
    CHECK(machine->pvr_fb_cfg_1 == UINT32_C(0x0000000d));
    CHECK(machine->pvr_fb_addr == UINT32_C(0x00200000));
    CHECK(machine->pvr_fb_size == UINT32_C(0x00077e7f));
    CHECK(read_word(machine, UINT32_C(0xa05f8044)) == UINT32_C(0x0000000d));
    CHECK(read_word(machine, UINT32_C(0xa05f8050)) == UINT32_C(0x00200000));
    CHECK(read_word(machine, UINT32_C(0xa05f805c)) == UINT32_C(0x00077e7f));
    CHECK(machine->counters.pvr_writes == 3U);
    /* The failing counterpart: a write outside the PVR range latches nothing. */
    CHECK(boot_store(machine, UINT32_C(0xa05f7000), 4U, UINT32_C(0xdeadbeef)) == 1);
    CHECK(machine->pvr_fb_cfg_1 == UINT32_C(0x0000000d));
    puts("CONTROL boot-pvr-latch verified");
    db_destroy(machine);
    return 0;
}

/* SPG_CONTROL at 0xA05F80D4 latches into the boot-profile-unused cfg_2 field and reads back. */
static int test_spg_control(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0xa05f80d4), 4U, UINT32_C(0x00050136)) == 1);
    CHECK(machine->pvr_fb_cfg_2 == UINT32_C(0x00050136));
    CHECK(read_word(machine, UINT32_C(0xa05f80d4)) == UINT32_C(0x00050136));
    CHECK(machine->counters.pvr_writes == 1U);
    puts("CONTROL boot-pvr-spg-control verified");
    db_destroy(machine);
    return 0;
}

/* FB_R_CFG2 at 0xA05F8048 is accepted and recorded, never latched. */
static int test_cfg2_recorded(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    const uint32_t before = machine->pvr_fb_cfg_2;
    CHECK(boot_store(machine, UINT32_C(0xa05f8048), 4U, UINT32_C(0x12345678)) == 1);
    CHECK(machine->counters.last_device_write == UINT32_C(0xa05f8048));
    CHECK(machine->counters.pvr_writes == 1U);
    CHECK(machine->pvr_fb_cfg_2 == before);
    CHECK(read_word(machine, UINT32_C(0xa05f8048)) == 0U);
    puts("CONTROL boot-pvr-cfg2-recorded verified");
    db_destroy(machine);
    return 0;
}

/* FB_R_SOF2 and FB_W_SOF1 latch into the boot-profile-unused cable and seq slots and read back. */
static int test_sof2_wsof1(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0xa05f8054), 4U, UINT32_C(0x11111111)) == 1);
    CHECK(boot_store(machine, UINT32_C(0xa05f8060), 4U, UINT32_C(0x22222222)) == 1);
    CHECK(machine->cable == UINT32_C(0x11111111));
    CHECK(machine->seq == UINT32_C(0x22222222));
    CHECK(read_word(machine, UINT32_C(0xa05f8054)) == UINT32_C(0x11111111));
    CHECK(read_word(machine, UINT32_C(0xa05f8060)) == UINT32_C(0x22222222));
    puts("CONTROL boot-pvr-sof2-wsof1 verified");
    db_destroy(machine);
    return 0;
}

/* The video profile keeps its own cable port and sequence words and never resolves the TA window. */
static int test_profiles(void) {
    db_machine *scene = NULL, *video = NULL;
    int index = -1;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &scene) == DB_OK);
    CHECK(resolve_memory(scene, UINT32_C(0xa05f8044), 4U, 4U, 1, 0, &index) == DB_MEMORY_PVR);
    CHECK(resolve_memory(scene, UINT32_C(0x10000000), 4U, 4U, 1, 0, &index) == DB_MEMORY_INVALID);
    db_destroy(scene);
    CHECK(db_create(DB_VIDEO_PROFILE_ID, &video) == DB_OK);
    CHECK(resolve_memory(video, UINT32_C(0xa05f8054), 4U, 4U, 1, 1, &index) == DB_MEMORY_SEQ);
    CHECK(resolve_memory(video, UINT32_C(0xff800030), 2U, 2U, 1, 1, &index) == DB_MEMORY_CABLE);
    CHECK(resolve_memory(video, UINT32_C(0x10000000), 4U, 4U, 1, 1, &index) == DB_MEMORY_INVALID);
    uint32_t encoded = 0U;
    CHECK(boot_resolve(video, UINT32_C(0xa05f8044), 4U, &encoded) == DB_MEMORY_INVALID);
    puts("CONTROL boot-pvr-video-profile verified");
    db_destroy(video);
    return 0;
}

/* Every write in the PVR range increments pvr_writes, including an unknown offset. */
static int test_count(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0xa05f8044), 4U, UINT32_C(0x0d)) == 1);
    CHECK(boot_store(machine, UINT32_C(0xa05f8048), 4U, UINT32_C(0x1)) == 1);
    CHECK(boot_store(machine, UINT32_C(0xa05f8064), 4U, UINT32_C(0x2)) == 1);
    CHECK(boot_store(machine, UINT32_C(0xa05f8044), 2U, UINT32_C(0x3)) == 1);
    CHECK(machine->counters.pvr_writes == 4U);
    puts("CONTROL boot-pvr-count verified");
    db_destroy(machine);
    return 0;
}

/* An unknown PVR offset is accepted, counted and recorded without a fault and is never claimed as latched. */
static int test_unknown(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0xa05f8064), 4U, UINT32_C(0xabcd)) == 1);
    CHECK(machine->counters.pvr_writes == 1U);
    CHECK(machine->counters.last_device_write == UINT32_C(0xa05f8064));
    CHECK(read_word(machine, UINT32_C(0xa05f8064)) == 0U);
    CHECK(machine->pvr_fb_cfg_1 == 0U && machine->pvr_fb_addr == 0U && machine->pvr_fb_size == 0U);
    puts("CONTROL boot-pvr-unknown verified");
    db_destroy(machine);
    return 0;
}

/* A Holly SPG word still reaches the Holly model and does not latch a pvr_fb_* field. */
static int test_holly(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0xa05f80cc), 4U, UINT32_C(0x00150136)) == 1);
    CHECK(machine->holly.vint == UINT32_C(0x00150136));
    CHECK(read_word(machine, UINT32_C(0xa05f80cc)) == UINT32_C(0x00150136));
    CHECK(machine->pvr_fb_cfg_1 == 0U && machine->pvr_fb_cfg_2 == 0U);
    CHECK(machine->counters.pvr_writes == 0U);
    puts("CONTROL boot-pvr-holly verified");
    db_destroy(machine);
    return 0;
}

/* The store queue still latches every byte of the 32-byte span. */
static int test_sq(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0xe0000000), 4U, UINT32_C(0x11223344)) == 1);
    CHECK(machine->boot_sq[0][0] == 0x44U && machine->boot_sq[0][1] == 0x33U);
    CHECK(machine->boot_sq[0][2] == 0x22U && machine->boot_sq[0][3] == 0x11U);
    puts("CONTROL boot-pvr-sq verified");
    db_destroy(machine);
    return 0;
}

/* A PREF drain to RAM writes the 32 store-queue bytes. */
static int test_pref_ram(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    machine->boot_qacr[0] = UINT32_C(0x0c); /* area bits 0x0C -> RAM 0x0C000000 */
    for (unsigned i = 0U; i < 32U; ++i) machine->boot_sq[0][i] = (uint8_t)(0x80U + i);
    db_stop stop = DB_STOP_BUDGET;
    CHECK(boot_pref_drain(machine, UINT32_C(0xe0000000), &stop) == 1);
    for (unsigned i = 0U; i < 32U; ++i) CHECK(machine->scene_ram[i] == (uint8_t)(0x80U + i));
    puts("CONTROL boot-pref-ram verified");
    db_destroy(machine);
    return 0;
}

/* A PREF drain to the TA window counts once, records the destination and writes no bytes. */
static int test_pref_ta(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    machine->boot_qacr[0] = UINT32_C(0x10); /* area bits 0x10 -> 0x10000000 */
    for (unsigned i = 0U; i < 32U; ++i) machine->boot_sq[0][i] = (uint8_t)(0xa0U + i);
    uint8_t ram_before[32];
    memcpy(ram_before, machine->scene_ram, sizeof ram_before);
    db_stop stop = DB_STOP_BUDGET;
    CHECK(boot_pref_drain(machine, UINT32_C(0xe0000000), &stop) == 1);
    CHECK(machine->counters.ta_writes == 1U);
    CHECK(machine->counters.last_device_write == UINT32_C(0x10000000));
    CHECK(memcmp(ram_before, machine->scene_ram, sizeof ram_before) == 0);
    for (unsigned i = 0U; i < 32U; ++i) CHECK(machine->scene_vram[i] == 0U);
    puts("CONTROL boot-pref-ta verified");
    db_destroy(machine);
    return 0;
}

/* A direct TA store counts once, records the destination, reads zero and never faults. */
static int test_ta_store(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0x10000000), 4U, UINT32_C(0xdeadbeef)) == 1);
    CHECK(machine->counters.ta_writes == 1U);
    CHECK(machine->counters.last_device_write == UINT32_C(0x10000000));
    CHECK(boot_load(machine, UINT32_C(0x10000000), 4U) == 0U);
    CHECK(machine->counters.last_device_read == UINT32_C(0x10000000));
    puts("CONTROL boot-ta-store verified");
    db_destroy(machine);
    return 0;
}

/* A PREF drain to ROM or flash still stops with a store fault and mutates nothing. */
static int test_pref_fault(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    for (unsigned i = 0U; i < 32U; ++i) machine->boot_sq[0][i] = (uint8_t)(0x40U + i);
    machine->boot_qacr[0] = 0U; /* area bits 0 -> the address bits choose ROM or flash */
    uint8_t ram_before[32];
    memcpy(ram_before, machine->scene_ram, sizeof ram_before);
    db_stop stop = DB_STOP_BUDGET;
    CHECK(boot_pref_drain(machine, UINT32_C(0xe0000000), &stop) == 0);
    CHECK(stop == DB_STOP_STORE_FAULT);
    CHECK(memcmp(ram_before, machine->scene_ram, sizeof ram_before) == 0);
    CHECK(machine->counters.ta_writes == 0U && machine->counters.pvr_writes == 0U);
    stop = DB_STOP_BUDGET;
    CHECK(boot_pref_drain(machine, UINT32_C(0xe0200000), &stop) == 0); /* 0x00200000: flash */
    CHECK(stop == DB_STOP_STORE_FAULT);
    CHECK(machine->counters.ta_writes == 0U);
    puts("CONTROL boot-pref-fault verified");
    db_destroy(machine);
    return 0;
}

/* A word or byte store merges the addressed lane into the latched register instead of being
 * discarded: the boot chain programs several 32-bit registers as 16-bit halves. */
static int test_byte_lane_latch(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_store(machine, UINT32_C(0xa05f8044), 4U, UINT32_C(0x12345678)) == 1);
    CHECK(boot_store(machine, UINT32_C(0xa05f8044), 2U, UINT32_C(0xabcd)) == 1); /* low half */
    CHECK(machine->pvr_fb_cfg_1 == UINT32_C(0x1234abcd));
    CHECK(boot_store(machine, UINT32_C(0xa05f8045), 1U, UINT32_C(0xef)) == 1);   /* second byte */
    CHECK(machine->pvr_fb_cfg_1 == UINT32_C(0x1234efcd));
    CHECK(machine->counters.pvr_writes == 3U);
    CHECK(read_word(machine, UINT32_C(0xa05f8044)) == UINT32_C(0x1234efcd));
    puts("CONTROL boot-pvr-byte-lane verified");
    db_destroy(machine);
    return 0;
}

/* The PVR names itself at offsets 0 and 4, in every access width, and ignores writes there. */
static int test_identity(void) {
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_load(machine, UINT32_C(0xa05f8000), 4U) == UINT32_C(0x17fd11db));
    CHECK(boot_load(machine, UINT32_C(0xa05f8004), 4U) == UINT32_C(0x11));
    CHECK(boot_load(machine, UINT32_C(0xa05f8001), 1U) == UINT32_C(0x11));
    CHECK(boot_load(machine, UINT32_C(0xa05f8002), 2U) == UINT32_C(0x17fd));
    CHECK(boot_store(machine, UINT32_C(0xa05f8000), 4U, 0U));
    CHECK(read_word(machine, UINT32_C(0xa05f8000)) == UINT32_C(0x17fd11db));
    CHECK(read_word(machine, UINT32_C(0xa05f8004)) == UINT32_C(0x11));
    puts("CONTROL boot-pvr-identity verified");
    db_destroy(machine);
    return 0;
}

/* SPG_STATUS bit 13 follows the SPG_VBLANK interval, including one that wraps past the last line. */
static int test_vsync(void) {
    static const uint32_t lines[5] = {0U, 9U, 10U, 19U, 20U};
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine));
    CHECK(boot_load(machine, UINT32_C(0xa05f80dc), 4U) == UINT32_C(0x01500104));
    machine->holly.load = UINT32_C(0x020c0359);
    machine->holly.running = 1U;
    for (int wrap = 0; wrap < 2; ++wrap) {
        CHECK(boot_store(machine, UINT32_C(0xa05f80dc), 4U, wrap ? UINT32_C(0x000a0014) : UINT32_C(0x0014000a)));
        for (int i = 0; i < 5; ++i) {
            for (machine->state.retired = 0U;
                 (boot_load(machine, UINT32_C(0xa05f810c), 4U) & UINT32_C(0x3ff)) != lines[i];
                 ++machine->state.retired) CHECK(machine->state.retired < UINT32_C(10000000));
            const int inside = wrap ? (lines[i] >= 20U || lines[i] < 10U) : (lines[i] >= 10U && lines[i] < 20U);
            CHECK(((boot_load(machine, UINT32_C(0xa05f810c), 4U) >> 13U) & 1U) == (uint32_t)inside);
        }
    }
    puts("CONTROL boot-pvr-vsync verified");
    db_destroy(machine);
    return 0;
}

int main(void) {
    if (test_identity() != 0) return 1;
    if (test_vsync() != 0) return 1;
    if (test_display_latch() != 0) return 1;
    if (test_spg_control() != 0) return 1;
    if (test_cfg2_recorded() != 0) return 1;
    if (test_sof2_wsof1() != 0) return 1;
    if (test_profiles() != 0) return 1;
    if (test_count() != 0) return 1;
    if (test_unknown() != 0) return 1;
    if (test_holly() != 0) return 1;
    if (test_sq() != 0) return 1;
    if (test_pref_ram() != 0) return 1;
    if (test_pref_ta() != 0) return 1;
    if (test_ta_store() != 0) return 1;
    if (test_pref_fault() != 0) return 1;
    if (test_byte_lane_latch() != 0) return 1;
    puts("PASS: boot_pvr controls=16");
    return 0;
}
