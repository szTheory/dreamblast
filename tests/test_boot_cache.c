/* Same-source private boundary probe for the boot profile's cache and store-queue surface: the
 * functional CCR read-back and ORA-gated OCRAM, QACR0/1, the store-queue window and the PREF drain,
 * the cache-array accept-and-record windows, and the boot-gated OCB/MOVCA/SLEEP/LDTLB predicate. It
 * includes the Core source so it reads the hidden boot fields directly; it is an implementation-aware
 * regression and atomicity check of this Core, not an independent oracle.
 *
 * It proves: CCR write 0x0909 reads back 0x0101 and 0x0929 reads 0x0121 (bits 3 and 11 forced 0);
 * the area-7 CCR alias answers the same; ORA (bit 5) gates the 8 KiB OCRAM at 0x7C000000 and
 * 0xFC000000; QACR0/1 store; the whole store-queue window aliases two 32-byte queues; PREF drains
 * exactly 32 bytes to the QACR-composed address; an unmapped destination is accepted and recorded; a
 * read-only destination is refused atomically; the four cache arrays accept and record writes and
 * read 0; OCBI/OCBP/OCBWB/SLEEP/LDTLB retire as no-ops in boot and MOVCA.L is the plain store; RTS
 * and RTE keep their meanings; and a non-boot profile still stops on OCBI.
 *
 * Output lines: one CONTROL line per checked property and one PASS line. */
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

static int boot_create(db_machine **out) {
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

static db_memory_kind map(db_machine *machine, uint32_t address, size_t length, unsigned width,
                          int *index) {
    *index = -1;
    return resolve_memory(machine, address, length, width, 0, 1, index);
}

static int read32(db_machine *machine, uint32_t address, uint32_t *value) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, 4U, 4U, &index);
    if (kind == DB_MEMORY_INVALID) return 0;
    *value = read_bus(machine, kind, address, 4U, index);
    return 1;
}

static int write32(db_machine *machine, uint32_t address, uint32_t value) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, 4U, 4U, &index);
    db_stop fault = DB_STOP_BUDGET;
    return kind != DB_MEMORY_INVALID &&
        write_bus(machine, kind, address, 4U, index, value, &fault) != 0;
}

static int read8(db_machine *machine, uint32_t address, uint8_t *value) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, 1U, 1U, &index);
    if (kind == DB_MEMORY_INVALID) return 0;
    *value = (uint8_t)read_bus(machine, kind, address, 1U, index);
    return 1;
}

static int write8(db_machine *machine, uint32_t address, uint8_t value) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, 1U, 1U, &index);
    db_stop fault = DB_STOP_BUDGET;
    return kind != DB_MEMORY_INVALID &&
        write_bus(machine, kind, address, 1U, index, value, &fault) != 0;
}

static int window_is(db_machine *machine, uint32_t address, size_t length, unsigned width,
                     uint32_t window) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, length, width, &index);
    return kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == window;
}

static void put_rom_word(db_machine *machine, uint32_t word_offset, uint16_t word) {
    machine->bios[(size_t)word_offset * 2U] = (uint8_t)(word & UINT16_C(0x00ff));
    machine->bios[(size_t)word_offset * 2U + 1U] = (uint8_t)(word >> 8U);
}

static int run_one(db_machine *machine, db_run_result *result) {
    machine->state.pc = DB_BOOT_RESET_PC;
    return db_run(machine, 1U, result) == DB_OK;
}

/* ---- CCR read-back and OCRAM gating ---- */
static int test_ccr(void) {
    db_machine *machine = NULL;
    CHECK(boot_create(&machine));
    uint32_t value = 0U;
    CHECK(write32(machine, UINT32_C(0xff00001c), UINT32_C(0x00000909)));
    CHECK(read32(machine, UINT32_C(0xff00001c), &value) && value == UINT32_C(0x00000101));
    CHECK(write32(machine, UINT32_C(0xff00001c), UINT32_C(0x00000929)));
    CHECK(read32(machine, UINT32_C(0xff00001c), &value) && value == UINT32_C(0x00000121));
    CHECK(read32(machine, UINT32_C(0x1f00001c), &value) && value == UINT32_C(0x00000121));
    CHECK(window_is(machine, UINT32_C(0xff00001c), 4U, 4U, DB_BOOT_WINDOW_CCR));
    CHECK(window_is(machine, UINT32_C(0x1f00001c), 4U, 4U, DB_BOOT_WINDOW_CCR));
    puts("CONTROL ccr-readback verified");
    db_destroy(machine);
    return 0;
}

static int test_ocram(void) {
    db_machine *machine = NULL;
    CHECK(boot_create(&machine));
    CHECK(write32(machine, UINT32_C(0xff00001c), UINT32_C(0x00000101))); /* ORA clear */
    CHECK(window_is(machine, UINT32_C(0x7c000000), 1U, 1U, DB_BOOT_WINDOW_OPEN_BUS));
    CHECK(window_is(machine, UINT32_C(0xfc000000), 1U, 1U, DB_BOOT_WINDOW_OPEN_BUS));
    uint8_t byte = 0U;
    CHECK(read8(machine, UINT32_C(0x7c000000), &byte) && byte == 0U);
    CHECK(read8(machine, UINT32_C(0xfc000000), &byte) && byte == 0U);
    puts("CONTROL ocram-gate verified");

    CHECK(write32(machine, UINT32_C(0xff00001c), UINT32_C(0x00000121))); /* ORA set */
    CHECK(window_is(machine, UINT32_C(0x7c000000), 1U, 1U, DB_BOOT_WINDOW_OCRAM));
    CHECK(window_is(machine, UINT32_C(0xfc000000), 1U, 1U, DB_BOOT_WINDOW_OCRAM));
    machine->counters.last_device_write = 0U;
    CHECK(write8(machine, UINT32_C(0x7c000000), UINT8_C(0x5a)));
    CHECK(machine->counters.last_device_write == UINT32_C(0x7c000000));
    CHECK(read8(machine, UINT32_C(0xfc000000), &byte) && byte == UINT8_C(0x5a));
    CHECK(machine->counters.last_device_read == UINT32_C(0xfc000000));
    CHECK(write8(machine, UINT32_C(0xfc001fff), UINT8_C(0xa5)));
    CHECK(read8(machine, UINT32_C(0x7c001fff), &byte) && byte == UINT8_C(0xa5));
    puts("CONTROL ocram-bytes verified");

    CHECK(window_is(machine, UINT32_C(0xfc002000), 1U, 1U, DB_BOOT_WINDOW_OPEN_BUS));
    CHECK(window_is(machine, UINT32_C(0x7c002000), 1U, 1U, DB_BOOT_WINDOW_OPEN_BUS));
    CHECK(read8(machine, UINT32_C(0xfc002000), &byte) && byte == 0U);
    puts("CONTROL ocram-bound verified");
    db_destroy(machine);
    return 0;
}

static int test_reset(void) {
    db_machine *machine = NULL;
    CHECK(boot_create(&machine));
    CHECK(write32(machine, UINT32_C(0xff00001c), UINT32_C(0x00000121)));
    CHECK(write8(machine, UINT32_C(0x7c000000), UINT8_C(0x33)));
    CHECK(db_reset(machine) == DB_OK);
    uint32_t value = 0U;
    uint8_t byte = 0U;
    CHECK(read32(machine, UINT32_C(0xff00001c), &value) && value == 0U);
    CHECK(window_is(machine, UINT32_C(0xfc000000), 1U, 1U, DB_BOOT_WINDOW_OPEN_BUS));
    CHECK(read8(machine, UINT32_C(0xfc000000), &byte) && byte == 0U);
    puts("CONTROL reset-clears verified");
    db_destroy(machine);
    return 0;
}

/* ---- QACR0/1 and the store queues ---- */
static int test_qacr(void) {
    db_machine *machine = NULL;
    CHECK(boot_create(&machine));
    uint32_t value = 0U;
    CHECK(write32(machine, UINT32_C(0xff000038), UINT32_C(0x0000000c)));
    CHECK(write32(machine, UINT32_C(0xff00003c), UINT32_C(0x0000001c)));
    CHECK(read32(machine, UINT32_C(0xff000038), &value) && value == UINT32_C(0x0000000c));
    CHECK(read32(machine, UINT32_C(0xff00003c), &value) && value == UINT32_C(0x0000001c));
    CHECK(read32(machine, UINT32_C(0x1f000038), &value) && value == UINT32_C(0x0000000c));
    CHECK(read32(machine, UINT32_C(0x1f00003c), &value) && value == UINT32_C(0x0000001c));
    CHECK(machine->boot_qacr[0] == UINT32_C(0x0000000c) &&
          machine->boot_qacr[1] == UINT32_C(0x0000001c));
    puts("CONTROL qacr-registers verified");
    db_destroy(machine);
    return 0;
}

static int test_store_queue(void) {
    db_machine *machine = NULL;
    CHECK(boot_create(&machine));
    uint32_t value = 0U;
    CHECK(write32(machine, UINT32_C(0xe0000000), UINT32_C(0x11223344)));
    CHECK(read32(machine, UINT32_C(0xe0000000), &value) && value == 0U);
    CHECK(machine->boot_sq[0][0] == UINT8_C(0x44) && machine->boot_sq[0][1] == UINT8_C(0x33) &&
          machine->boot_sq[0][2] == UINT8_C(0x22) && machine->boot_sq[0][3] == UINT8_C(0x11));
    /* An aliased address beyond the two base addresses lands in the expected queue and offset. */
    CHECK(write32(machine, UINT32_C(0xe0010000), UINT32_C(0x55667788)));
    CHECK(machine->boot_sq[0][0] == UINT8_C(0x88) && machine->boot_sq[0][3] == UINT8_C(0x55));
    CHECK(write32(machine, UINT32_C(0xe0030020), UINT32_C(0x99aabbcc)));
    CHECK(machine->boot_sq[1][0] == UINT8_C(0xcc) && machine->boot_sq[1][1] == UINT8_C(0xbb) &&
          machine->boot_sq[1][2] == UINT8_C(0xaa) && machine->boot_sq[1][3] == UINT8_C(0x99));
    CHECK(read32(machine, UINT32_C(0xe0030020), &value) && value == 0U);
    puts("CONTROL store-queue-writes verified");
    db_destroy(machine);
    return 0;
}

/* Fills one queue with a known 32-byte ramp and returns the first byte written. */
static void fill_queue(db_machine *machine, uint32_t base, uint8_t seed) {
    for (uint32_t i = 0U; i < 32U; i += 4U) {
        const uint32_t chunk = ((uint32_t)seed + i) | ((uint32_t)(seed + i + 1U) << 8U) |
            ((uint32_t)(seed + i + 2U) << 16U) | ((uint32_t)(seed + i + 3U) << 24U);
        (void)write32(machine, base + i, chunk);
    }
}

static int pref_run(db_machine *machine, uint32_t queue_address, db_run_result *result) {
    put_rom_word(machine, 0U, UINT16_C(0x0083)); /* PREF @R0 */
    machine->state.gpr[0] = queue_address;
    return run_one(machine, result);
}

static int test_pref_drain(void) {
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(boot_create(&machine));
    fill_queue(machine, UINT32_C(0xe0000000), UINT8_C(0x10));
    CHECK(write32(machine, UINT32_C(0xff000038), UINT32_C(0x0000000c))); /* QACR0 -> physical 0x0C000000 */
    CHECK(pref_run(machine, UINT32_C(0xe0000000), &result));
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
    for (uint32_t i = 0U; i < 32U; i += 4U) {
        uint32_t value = 0U;
        CHECK(read32(machine, UINT32_C(0x0c000000) + i, &value));
        CHECK(value == (((uint32_t)UINT8_C(0x10) + i) | ((uint32_t)(UINT8_C(0x10) + i + 1U) << 8U) |
                        ((uint32_t)(UINT8_C(0x10) + i + 2U) << 16U) |
                        ((uint32_t)(UINT8_C(0x10) + i + 3U) << 24U)));
    }
    puts("CONTROL pref-drain-sq0 verified");

    fill_queue(machine, UINT32_C(0xe0000020), UINT8_C(0x40));
    CHECK(write32(machine, UINT32_C(0xff00003c), UINT32_C(0x0000000d))); /* QACR1 -> physical 0x0C000000 */
    CHECK(pref_run(machine, UINT32_C(0xe0000020), &result));
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
    for (uint32_t i = 0U; i < 32U; i += 4U) {
        uint32_t value = 0U;
        CHECK(read32(machine, UINT32_C(0x0c000020) + i, &value));
        CHECK(value == (((uint32_t)UINT8_C(0x40) + i) | ((uint32_t)(UINT8_C(0x40) + i + 1U) << 8U) |
                        ((uint32_t)(UINT8_C(0x40) + i + 2U) << 16U) |
                        ((uint32_t)(UINT8_C(0x40) + i + 3U) << 24U)));
    }
    puts("CONTROL pref-drain-sq1 verified");

    /* QACR0 = 0x08 composes physical 0x08000000, which no window maps: accepted and recorded. */
    CHECK(write32(machine, UINT32_C(0xff000038), UINT32_C(0x00000008)));
    machine->counters.last_device_write = 0U;
    db_stop stop = DB_STOP_BUDGET;
    CHECK(boot_pref_drain(machine, UINT32_C(0xe0000000), &stop) == 1);
    CHECK(machine->counters.last_device_write == UINT32_C(0x08000000));
    CHECK(pref_run(machine, UINT32_C(0xe0000000), &result));
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
    puts("CONTROL pref-unmapped-recorded verified");

    /* QACR0 = 0 with PREF @0xE0000000 composes physical 0 (ROM): refused, nothing retired or mutated. */
    CHECK(write32(machine, UINT32_C(0xff000038), 0U));
    put_rom_word(machine, 0U, UINT16_C(0x0083));
    machine->state.gpr[0] = UINT32_C(0xe0000000);
    machine->state.pc = DB_BOOT_RESET_PC;
    db_machine before;
    memcpy(&before, machine, sizeof(before));
    static uint8_t ram_before[DB_SCENE_RAM_SIZE];
    memcpy(ram_before, machine->scene_ram, sizeof(ram_before));
    stop = DB_STOP_BUDGET;
    CHECK(boot_pref_drain(machine, UINT32_C(0xe0000000), &stop) == 0);
    CHECK(stop == DB_STOP_STORE_FAULT);
    CHECK(memcmp(&before, machine, sizeof(before)) == 0);
    CHECK(memcmp(ram_before, machine->scene_ram, sizeof(ram_before)) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_STORE_FAULT && result.retired == 0U);
    CHECK(memcmp(&before, machine, sizeof(before)) == 0);
    CHECK(memcmp(ram_before, machine->scene_ram, sizeof(ram_before)) == 0);
    puts("CONTROL pref-readonly-refused verified");
    db_destroy(machine);
    return 0;
}

/* ---- cache arrays and the OCB/MOVCA predicate ---- */
static int test_cache_arrays(void) {
    static const uint32_t bases[4] = {UINT32_C(0xf0000000), UINT32_C(0xf1000000),
                                      UINT32_C(0xf4000000), UINT32_C(0xf5000000)};
    db_machine *machine = NULL;
    CHECK(boot_create(&machine));
    for (uint32_t i = 0U; i < 4U; ++i) {
        int index = -1;
        const db_memory_kind kind = map(machine, bases[i], 4U, 4U, &index);
        CHECK(kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_CACHE &&
              DB_BOOT_OFFSET((uint32_t)index) == i);
        machine->counters.last_device_write = 0U;
        machine->counters.last_device_read = 0U;
        CHECK(write32(machine, bases[i], UINT32_C(0xdeadbeef) + i));
        CHECK(machine->counters.last_device_write == bases[i]);
        uint32_t value = UINT32_MAX;
        CHECK(read32(machine, bases[i], &value) && value == 0U);
        CHECK(machine->counters.last_device_read == bases[i]);
    }
    CHECK(machine->boot_ccr == 0U && machine->boot_qacr[0] == 0U && machine->boot_qacr[1] == 0U);
    puts("CONTROL cache-arrays verified");
    db_destroy(machine);
    return 0;
}

static int test_ocb_hints(void) {
    static const uint16_t hints[3] = {UINT16_C(0x0193), UINT16_C(0x01a3), UINT16_C(0x01b3)};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(boot_create(&machine));
    static uint8_t ram_before[DB_SCENE_RAM_SIZE];
    memcpy(ram_before, machine->scene_ram, sizeof(ram_before));
    for (uint32_t i = 0U; i < 3U; ++i) {
        put_rom_word(machine, 0U, hints[i]);
        machine->state.gpr[1] = UINT32_C(0x0c000200);
        machine->counters.last_device_write = 0U;
        CHECK(run_one(machine, &result));
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
        CHECK(machine->state.pc == DB_BOOT_RESET_PC + 2U);
        CHECK(machine->counters.last_device_write == 0U);
        CHECK(memcmp(ram_before, machine->scene_ram, sizeof(ram_before)) == 0);
    }
    puts("CONTROL ocb-hints verified");
    /* The SLEEP and LDTLB matches are exact: 0x0n1b/0x0n2b with a nonzero register field are not
     * hints and still stop unsupported, as does 0x0n0b (RTS with a nonzero register field). */
    static const uint16_t undefined[3] = {UINT16_C(0x010b), UINT16_C(0x011b), UINT16_C(0x012b)};
    for (uint32_t i = 0U; i < 3U; ++i) {
        put_rom_word(machine, 0U, undefined[i]);
        CHECK(run_one(machine, &result));
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
    }
    db_destroy(machine);
    return 0;
}

static int test_movca(void) {
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(boot_create(&machine));
    put_rom_word(machine, 0U, UINT16_C(0x01c3)); /* MOVCA.L R0,@R1 */
    machine->state.gpr[0] = UINT32_C(0x11223344);
    machine->state.gpr[1] = UINT32_C(0x0c000100);
    CHECK(run_one(machine, &result));
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
    uint32_t value = 0U;
    CHECK(read32(machine, UINT32_C(0x0c000100), &value) && value == UINT32_C(0x11223344));
    puts("CONTROL movca-store verified");

    /* A read-only destination faults exactly as a normal longword store and mutates nothing. */
    machine->state.gpr[1] = UINT32_C(0xa0000000);
    machine->state.pc = DB_BOOT_RESET_PC;
    db_machine before;
    memcpy(&before, machine, sizeof(before));
    static uint8_t ram_before[DB_SCENE_RAM_SIZE];
    memcpy(ram_before, machine->scene_ram, sizeof(ram_before));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_STORE_FAULT && result.retired == 0U);
    CHECK(memcmp(&before, machine, sizeof(before)) == 0);
    CHECK(memcmp(ram_before, machine->scene_ram, sizeof(ram_before)) == 0);
    puts("CONTROL movca-fault verified");
    db_destroy(machine);
    return 0;
}

static int test_sleep_ldtlb(void) {
    static const uint16_t words[2] = {UINT16_C(0x001b), UINT16_C(0x003b)};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(boot_create(&machine));
    for (uint32_t i = 0U; i < 2U; ++i) {
        put_rom_word(machine, 0U, words[i]);
        CHECK(run_one(machine, &result));
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
        CHECK(machine->state.pc == DB_BOOT_RESET_PC + 2U);
    }
    puts("CONTROL sleep-ldtlb verified");
    db_destroy(machine);
    return 0;
}

static int test_rts_rte(void) {
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(boot_create(&machine));
    CHECK(machine->decode[UINT16_C(0x000b)] != 0U && machine->decode[UINT16_C(0x002b)] != 0U);
    /* RTS 0x000B keeps its meaning: the delay slot runs and the PC lands on PR. */
    put_rom_word(machine, 0U, UINT16_C(0x000b));
    put_rom_word(machine, 1U, UINT16_C(0x0009));
    machine->pr = UINT32_C(0xa0000010);
    machine->state.pc = DB_BOOT_RESET_PC;
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
    CHECK(machine->state.pc == UINT32_C(0xa0000010));
    /* RTE 0x002B keeps its meaning: SSR and SPC are restored and the delay slot runs under them. */
    put_rom_word(machine, 0U, UINT16_C(0x002b));
    put_rom_word(machine, 1U, UINT16_C(0x0009));
    machine->ssr = UINT32_C(0x400000f0);
    machine->spc = UINT32_C(0xa0000020);
    machine->state.pc = DB_BOOT_RESET_PC;
    machine->state.pending_branch = 0U;
    machine->state.branch_target = 0U;
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
    CHECK(machine->state.pc == UINT32_C(0xa0000020));
    puts("CONTROL rts-rte-rows verified");
    db_destroy(machine);
    return 0;
}

static int test_nonboot_ocbi(void) {
    db_machine *machine = NULL;
    db_run_result result;
    static const uint16_t program[2] = {UINT16_C(0x0193), UINT16_C(0xffff)};
    uint8_t bytes[4];
    CHECK(db_create(DB_PROGRAM_PROFILE_ID, &machine) == DB_OK);
    for (size_t i = 0U; i < 2U; ++i) {
        bytes[2U * i] = (uint8_t)(program[i] & UINT16_C(0x00ff));
        bytes[2U * i + 1U] = (uint8_t)(program[i] >> 8U);
    }
    CHECK(db_load(machine, bytes, sizeof(bytes), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
    CHECK(machine->decode[UINT16_C(0x0193)] == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
    puts("CONTROL nonboot-ocbi-stops verified");
    db_destroy(machine);
    return 0;
}

int main(void) {
    if (test_ccr() != 0) return 1;
    if (test_ocram() != 0) return 1;
    if (test_reset() != 0) return 1;
    if (test_qacr() != 0) return 1;
    if (test_store_queue() != 0) return 1;
    if (test_pref_drain() != 0) return 1;
    if (test_cache_arrays() != 0) return 1;
    if (test_ocb_hints() != 0) return 1;
    if (test_movca() != 0) return 1;
    if (test_sleep_ldtlb() != 0) return 1;
    if (test_rts_rte() != 0) return 1;
    if (test_nonboot_ocbi() != 0) return 1;
    (void)printf("PASS: boot_cache\n");
    return 0;
}
