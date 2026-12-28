/* The boot profile's universal memory map: every ROM, flash, RAM and VRAM alias, the P3 subrange
 * rules, the area-7/P4 mirror, the accepted-but-unmodelled stub windows, the fixed synthetic RTC and
 * the declared open bus. It drives the private bus seam directly (resolve_memory, read_bus,
 * write_bus) and the public db_read_memory, so it checks the same path the CPU unit uses.
 *
 * Usage: db-boot-map
 * Output lines: one CONTROL line per checked property and one PASS line. A failed case prints
 * FAIL case=NAME and exits non-zero. */
#include "db_internal.h"

#include <stdio.h>
#include <string.h>

#define CASE(name, condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL case=%s %s:%d: %s\n", (name), __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static uint8_t bios[DB_BIOS_BYTES];
static uint8_t flash[DB_FLASH_BYTES];

static void fill(uint8_t *bytes, size_t length, unsigned scale, unsigned add) {
    for (size_t i = 0U; i < length; ++i) bytes[i] = (uint8_t)(i * scale + add);
}

static db_memory_kind map(db_machine *machine, uint32_t address, size_t length, unsigned width,
                          int *index) {
    *index = -1;
    return resolve_memory(machine, address, length, width, 1, 1, index);
}

static int boot_map_create(db_machine **out) {
    *out = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, out) != DB_OK) return 0;
    if (db_set_firmware(*out, bios, flash) != DB_OK) {
        db_destroy(*out);
        *out = NULL;
        return 0;
    }
    return 1;
}

static uint32_t boot_word(db_machine *machine, uint32_t address, unsigned width) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, width, width, &index);
    if (kind == DB_MEMORY_INVALID) return UINT32_MAX;
    return read_bus(machine, kind, address, width, index);
}

static int boot_store(db_machine *machine, uint32_t address, unsigned width, uint32_t value) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, width, width, &index);
    db_stop fault = DB_STOP_BUDGET;
    return kind != DB_MEMORY_INVALID && write_bus(machine, kind, address, width, index, value, &fault) != 0;
}

static int zeros_at(db_machine *machine, uint32_t address, size_t length) {
    uint8_t got[16];
    if (length > sizeof(got) || db_read_memory(machine, address, got, length) != DB_OK) return 0;
    for (size_t i = 0U; i < length; ++i)
        if (got[i] != 0U) return 0;
    return 1;
}

static int test_ram_alias(void) {
    db_machine *machine = NULL;
    CASE("ram-create", boot_map_create(&machine));
    int index = -1;
    db_memory_kind kind = map(machine, UINT32_C(0x0c000000), 4U, 4U, &index);
    CASE("ram-kind", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_RAM &&
         DB_BOOT_OFFSET((uint32_t)index) == 0U);
    CASE("ram-store", boot_store(machine, UINT32_C(0x0c000000), 4U, UINT32_C(0x44332211)));
    static const uint32_t ram_forms[3] = {UINT32_C(0x8c000000), UINT32_C(0xac000000), UINT32_C(0xcc000000)};
    for (unsigned i = 0U; i < 3U; ++i) {
        kind = map(machine, ram_forms[i], 4U, 4U, &index);
        CASE("ram-alias-kind", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_RAM);
        CASE("ram-alias-value", boot_word(machine, ram_forms[i], 4U) == UINT32_C(0x44332211));
        uint8_t bytes[4];
        CASE("ram-alias-bytes", db_read_memory(machine, ram_forms[i], bytes, sizeof(bytes)) == DB_OK &&
             bytes[0] == UINT8_C(0x11) && bytes[3] == UINT8_C(0x44));
    }
    puts("CONTROL ram-alias verified");
    db_destroy(machine);
    return 0;
}

static int test_open_bus(void) {
    db_machine *machine = NULL;
    CASE("open-create", boot_map_create(&machine));
    static const uint32_t open_forms[4] = {UINT32_C(0xc0000000), UINT32_C(0xc0200000),
                                           UINT32_C(0xe4000000), UINT32_C(0xc8000000)};
    for (unsigned i = 0U; i < 4U; ++i) {
        int index = -1;
        const db_memory_kind kind = map(machine, open_forms[i], 4U, 4U, &index);
        CASE("open-bus-kind", kind == DB_MEMORY_BOOT &&
             DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_OPEN_BUS);
        CASE("open-bus-zero", boot_word(machine, open_forms[i], 4U) == 0U);
        CASE("open-bus-bytes", zeros_at(machine, open_forms[i], 16U));
    }
    CASE("open-bus-store", boot_store(machine, UINT32_C(0xe4000000), 4U, UINT32_C(0xdeadbeef)) &&
         machine->counters.last_device_write == UINT32_C(0xe4000000));
    puts("CONTROL open-bus verified");
    db_destroy(machine);
    return 0;
}

static int test_p3_subranges(void) {
    db_machine *machine = NULL;
    CASE("p3-create", boot_map_create(&machine));
    int index = -1;
    db_memory_kind kind = map(machine, UINT32_C(0xc4000000), 4U, 4U, &index);
    CASE("p3-vram", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_VRAM &&
         DB_BOOT_OFFSET((uint32_t)index) == 0U);
    kind = map(machine, UINT32_C(0xc77ffffc), 4U, 4U, &index);
    CASE("p3-vram-end", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_VRAM);
    kind = map(machine, UINT32_C(0xc77ffffe), 4U, 4U, &index);
    CASE("p3-vram-crossing", kind == DB_MEMORY_BOOT &&
         DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_OPEN_BUS);
    kind = map(machine, UINT32_C(0xcc000000), 4U, 4U, &index);
    CASE("p3-ram", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_RAM &&
         DB_BOOT_OFFSET((uint32_t)index) == 0U);
    kind = map(machine, UINT32_C(0xccfffffc), 4U, 4U, &index);
    CASE("p3-ram-end", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_RAM);
    /* No other P3 address maps to ROM or flash: the firmware physical ranges are open bus in P3. */
    static const uint32_t p3_not_firmware[3] = {UINT32_C(0xc0000000), UINT32_C(0xc0200000),
                                                UINT32_C(0xcd000000)};
    for (unsigned i = 0U; i < 3U; ++i) {
        kind = map(machine, p3_not_firmware[i], 4U, 4U, &index);
        CASE("p3-not-firmware", kind == DB_MEMORY_BOOT &&
             DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_OPEN_BUS);
    }
    /* A P3 VRAM write is visible through the P3 VRAM alias and is cleared by reset. */
    CASE("p3-vram-store", boot_store(machine, UINT32_C(0xc4000000), 4U, UINT32_C(0x11223344)) &&
         boot_word(machine, UINT32_C(0xc4000000), 4U) == UINT32_C(0x11223344));
    CASE("p3-vram-reset", db_reset(machine) == DB_OK && boot_word(machine, UINT32_C(0xc4000000), 4U) == 0U);
    puts("CONTROL p3-subranges verified");
    db_destroy(machine);
    return 0;
}

static int test_fetch_fault(void) {
    db_machine *machine = NULL;
    CASE("fetch-create", boot_map_create(&machine));
    db_run_result result;
    static const uint32_t unexecutable[4] = {UINT32_C(0xc0000000), UINT32_C(0xe0000000),
                                             UINT32_C(0x1f000000), UINT32_C(0x00700000)};
    for (unsigned i = 0U; i < 4U; ++i) {
        machine->state.pc = unexecutable[i];
        CASE("fetch-fault", db_run(machine, 1U, &result) == DB_OK &&
             result.stop == DB_STOP_FETCH_FAULT && result.retired == 0U &&
             result.fault_address == unexecutable[i]);
    }
    puts("CONTROL fetch-fault verified");
    db_destroy(machine);
    return 0;
}

/* With CCR.ORA set the on-chip RAM window is executable: a relocated routine and its literal pool
 * run from 0xFC000000 and its area-7 alias, not only from RAM and VRAM. */
static int test_ocram_execution(void) {
    db_machine *machine = NULL;
    db_run_result result;
    CASE("ocram-exec-create", boot_map_create(&machine));
    CASE("ocram-enable", boot_store(machine, UINT32_C(0xff00001c), 4U, UINT32_C(0x00000121)));
    CASE("ocram-nop-store", boot_store(machine, UINT32_C(0xfc000000), 2U, UINT16_C(0x0009)));
    machine->state.pc = UINT32_C(0xfc000000);
    CASE("ocram-fetch-retires", db_run(machine, 1U, &result) == DB_OK &&
         result.stop == DB_STOP_BUDGET && result.retired == 1U &&
         machine->state.pc == UINT32_C(0xfc000002));
    CASE("ocram-alias-store", boot_store(machine, UINT32_C(0x7c000002), 2U, UINT16_C(0x0009)));
    machine->state.pc = UINT32_C(0x7c000002);
    CASE("ocram-alias-fetch", db_run(machine, 1U, &result) == DB_OK &&
         result.stop == DB_STOP_BUDGET && result.retired == 1U &&
         machine->state.pc == UINT32_C(0x7c000004));
    /* MOV.L @(0,PC),R0 at 0xFC000010 reads its literal at 0xFC000014 from the same OCRAM window. */
    CASE("ocram-literal-store", boot_store(machine, UINT32_C(0xfc000010), 2U, UINT16_C(0xd000)) &&
         boot_store(machine, UINT32_C(0xfc000014), 2U, UINT16_C(0x1234)));
    machine->state.pc = UINT32_C(0xfc000010);
    CASE("ocram-literal", db_run(machine, 1U, &result) == DB_OK &&
         result.stop == DB_STOP_BUDGET && result.retired == 1U &&
         machine->state.gpr[0] == UINT32_C(0x1234));
    puts("CONTROL ocram-execution verified");
    db_destroy(machine);
    return 0;
}

static int test_rom_crossing(void) {
    db_machine *machine = NULL;
    CASE("rom-cross-create", boot_map_create(&machine));
    int index = -1;
    db_memory_kind kind = map(machine, UINT32_C(0x001ffffc), 4U, 4U, &index);
    CASE("rom-last-word", kind == DB_MEMORY_ROM && index == (int)UINT32_C(0x001ffffc));
    kind = map(machine, UINT32_C(0x001ffffe), 4U, 4U, &index);
    CASE("rom-crossing-kind", kind == DB_MEMORY_BOOT &&
         DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_OPEN_BUS);
    CASE("rom-crossing-zero", zeros_at(machine, UINT32_C(0x001ffffe), 4U));
    puts("CONTROL rom-crossing verified");
    db_destroy(machine);
    return 0;
}

static int test_p0_repeats_and_area7(void) {
    db_machine *machine = NULL;
    CASE("repeat-create", boot_map_create(&machine));
    int index = -1;
    static const uint32_t rom_repeats[3] = {UINT32_C(0x20000000), UINT32_C(0x40000000), UINT32_C(0x60000000)};
    for (unsigned i = 0U; i < 3U; ++i) {
        const db_memory_kind kind = map(machine, rom_repeats[i], 4U, 4U, &index);
        CASE("p0-repeat", kind == DB_MEMORY_ROM && index == 0);
        uint8_t bytes[4];
        CASE("p0-repeat-bytes", db_read_memory(machine, rom_repeats[i], bytes, sizeof(bytes)) == DB_OK &&
             memcmp(bytes, bios, sizeof(bytes)) == 0);
    }
    /* Physical area 7 mirrors the top 64 MiB of P4: 0x1C000000 and 0x7C000000 behave as 0xFC000000. */
    static const uint32_t area7_forms[3] = {UINT32_C(0x1c000000), UINT32_C(0x7c000000), UINT32_C(0xfc000000)};
    for (unsigned i = 0U; i < 3U; ++i) {
        const db_memory_kind kind = map(machine, area7_forms[i], 4U, 4U, &index);
        CASE("area7-mirror", kind == DB_MEMORY_BOOT &&
             DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_OPEN_BUS);
        CASE("area7-mirror-zero", zeros_at(machine, area7_forms[i], 4U));
    }
    puts("CONTROL p0-repeats-area7 verified");
    db_destroy(machine);
    return 0;
}

static int stub_row(db_machine *machine, uint32_t address, uint32_t row) {
    int index = -1;
    const db_memory_kind kind = map(machine, address, 4U, 4U, &index);
    return kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_STUB &&
        DB_BOOT_OFFSET((uint32_t)index) == row;
}

static int test_vram_aliases(void) {
    db_machine *machine = NULL;
    CASE("vram-create", boot_map_create(&machine));
    CASE("vram-store", boot_store(machine, UINT32_C(0x04000000), 4U, UINT32_C(0x5a5a5a5a)));
    /* The four physical windows and their P0/P1/P2/P3 forms all back the same bytes. */
    static const uint32_t vram_forms[16] = {
        UINT32_C(0x04000000), UINT32_C(0x05000000), UINT32_C(0x06000000), UINT32_C(0x07000000),
        UINT32_C(0x84000000), UINT32_C(0x85000000), UINT32_C(0x86000000), UINT32_C(0x87000000),
        UINT32_C(0xa4000000), UINT32_C(0xa5000000), UINT32_C(0xa6000000), UINT32_C(0xa7000000),
        UINT32_C(0xc4000000), UINT32_C(0xc5000000), UINT32_C(0xc6000000), UINT32_C(0xc7000000)};
    for (unsigned i = 0U; i < 16U; ++i) {
        int index = -1;
        const db_memory_kind kind = map(machine, vram_forms[i], 4U, 4U, &index);
        CASE("vram-alias-kind", kind == DB_MEMORY_BOOT &&
             DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_VRAM);
        CASE("vram-alias-value", boot_word(machine, vram_forms[i], 4U) == UINT32_C(0x5a5a5a5a));
    }
    CASE("vram-offset-store", boot_store(machine, UINT32_C(0x06000004), 4U, UINT32_C(0x11223344)) &&
         boot_word(machine, UINT32_C(0xc6000004), 4U) == UINT32_C(0x11223344));
    CASE("vram-reset", db_reset(machine) == DB_OK && boot_word(machine, UINT32_C(0x04000000), 4U) == 0U &&
         boot_word(machine, UINT32_C(0xc6000004), 4U) == 0U);
    puts("CONTROL vram-aliases verified");
    db_destroy(machine);
    return 0;
}

static int test_stub_windows(void) {
    db_machine *machine = NULL;
    CASE("stub-create", boot_map_create(&machine));
    /* P3 register addresses are the declared open bus; only P0/P1/P2 reach a register stub row. */
    CASE("stub-holly", stub_row(machine, UINT32_C(0x005f6800), 1U) &&
         stub_row(machine, UINT32_C(0x805f6800), 1U) && stub_row(machine, UINT32_C(0xa05f6800), 1U));
    CASE("stub-aica-register", stub_row(machine, UINT32_C(0x00700000), 2U) &&
         stub_row(machine, UINT32_C(0xa0700000), 2U));
    CASE("stub-aica-sound", stub_row(machine, UINT32_C(0x00800000), 3U) &&
         stub_row(machine, UINT32_C(0xa0800000), 3U));
    /* The area-7 forms of the P4 window reach the same stub row as 0xFF000000. */
    CASE("stub-p4", stub_row(machine, UINT32_C(0xff000000), 5U) &&
         stub_row(machine, UINT32_C(0x1f000000), 5U) && stub_row(machine, UINT32_C(0x7f000000), 5U));
    static const uint32_t stub_reads[4] = {UINT32_C(0x005f6800), UINT32_C(0x00700000),
                                           UINT32_C(0x00800000), UINT32_C(0xff000000)};
    for (unsigned i = 0U; i < 4U; ++i) {
        machine->counters.last_device_read = 0U;
        machine->counters.last_device_write = 0U;
        CASE("stub-read", boot_word(machine, stub_reads[i], 4U) == 0U &&
             machine->counters.last_device_read == stub_reads[i]);
        CASE("stub-write", boot_store(machine, stub_reads[i], 4U, UINT32_C(0xdeadbeef)) &&
             machine->counters.last_device_write == stub_reads[i]);
    }
    /* The declared open bus does not record a read event; only a stub or RTC read is a device event. */
    machine->counters.last_device_read = 0U;
    CASE("open-bus-read-uncounted", boot_word(machine, UINT32_C(0xe4000000), 4U) == 0U &&
         machine->counters.last_device_read == 0U);
    puts("CONTROL stub-windows verified");
    db_destroy(machine);
    return 0;
}

/* One representative address per runtime boot_stubs row, plus the open-bus fallback. Every row is
 * reachable through the same span_contains loop, so the ledger cannot drift from the resolver. */
static int test_stub_row_coverage(void) {
    db_machine *machine = NULL;
    CASE("rows-create", boot_map_create(&machine));
    static const struct {
        uint32_t address;
        uint32_t window;
        uint32_t offset;
    } rows[] = {
        {UINT32_C(0x005f6800), DB_BOOT_WINDOW_STUB, 1U},
        {UINT32_C(0x00700000), DB_BOOT_WINDOW_STUB, 2U},
        {UINT32_C(0x00800000), DB_BOOT_WINDOW_STUB, 3U},
        {UINT32_C(0xffc80000), DB_BOOT_WINDOW_RTC, 0U},
        {UINT32_C(0xff000000), DB_BOOT_WINDOW_STUB, 5U},
        {UINT32_C(0xe0000000), DB_BOOT_WINDOW_SQ, 0U},
        {UINT32_C(0xf0000000), DB_BOOT_WINDOW_CACHE, 0U},
        {UINT32_C(0xf1000000), DB_BOOT_WINDOW_CACHE, 1U},
        {UINT32_C(0xf4000000), DB_BOOT_WINDOW_CACHE, 2U},
        {UINT32_C(0xf5000000), DB_BOOT_WINDOW_CACHE, 3U},
    };
    for (size_t i = 0U; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        int index = -1;
        const db_memory_kind kind = map(machine, rows[i].address, 4U, 4U, &index);
        CASE("stub-row-kind", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == rows[i].window);
        CASE("stub-row-offset", DB_BOOT_OFFSET((uint32_t)index) == rows[i].offset);
    }
    /* An address in no row falls to the declared open bus. */
    int index = -1;
    CASE("stub-row-open", map(machine, UINT32_C(0xe4000000), 4U, 4U, &index) == DB_MEMORY_BOOT &&
         DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_OPEN_BUS);
    puts("CONTROL stub-row-coverage verified");
    db_destroy(machine);
    return 0;
}

static int test_rtc(void) {
    db_machine *machine = NULL;
    CASE("rtc-create", boot_map_create(&machine));
    int index = -1;
    db_memory_kind kind = map(machine, UINT32_C(0xffc80000), 1U, 1U, &index);
    CASE("rtc-kind", kind == DB_MEMORY_BOOT && DB_BOOT_WINDOW((uint32_t)index) == DB_BOOT_WINDOW_RTC &&
         DB_BOOT_OFFSET((uint32_t)index) == 0U);
    CASE("rtc-64cnt", boot_word(machine, UINT32_C(0xffc80000), 1U) == 0U);
    CASE("rtc-week", boot_word(machine, UINT32_C(0xffc80010), 1U) == 6U);
    CASE("rtc-day", boot_word(machine, UINT32_C(0xffc80014), 1U) == 1U);
    CASE("rtc-month", boot_word(machine, UINT32_C(0xffc80018), 1U) == 1U);
    CASE("rtc-year", boot_word(machine, UINT32_C(0xffc8001c), 2U) == UINT32_C(0x2000));
    CASE("rtc-alarm", boot_word(machine, UINT32_C(0xffc80020), 1U) == 0U &&
         machine->counters.last_device_read == UINT32_C(0xffc80020));
    CASE("rtc-write", boot_store(machine, UINT32_C(0xffc80008), 1U, UINT32_C(0x55)) &&
         machine->counters.last_device_write == UINT32_C(0xffc80008));
    CASE("rtc-unchanged", boot_word(machine, UINT32_C(0xffc80008), 1U) == 0U);
    puts("CONTROL rtc-synthetic verified");
    db_destroy(machine);
    return 0;
}

static int test_program_ccr(void) {
    db_machine *program = NULL;
    CASE("program-create", db_create(DB_PROGRAM_PROFILE_ID, &program) == DB_OK);
    program->state.pc = UINT32_C(0xac000000); /* the uncached alias: the existing CCR rule accepts from it */
    int index = -1;
    const db_memory_kind kind = resolve_memory(program, UINT32_C(0xff00001c), 4U, 4U, 1, 1, &index);
    CASE("program-ccr-kind", kind == DB_MEMORY_CCR);
    db_stop fault = DB_STOP_BUDGET;
    CASE("program-ccr-accepted", write_bus(program, kind, UINT32_C(0xff00001c), 4U, index,
                                           UINT32_C(0x090d), &fault) != 0);
    fault = DB_STOP_BUDGET;
    CASE("program-ccr-refused", write_bus(program, kind, UINT32_C(0xff00001c), 4U, index,
                                          UINT32_C(0x090e), &fault) == 0);
    puts("CONTROL program-ccr-unchanged verified");
    db_destroy(program);
    return 0;
}

int main(void) {
    fill(bios, sizeof(bios), 31U, 7U);
    fill(flash, sizeof(flash), 17U, 3U);
    if (test_ram_alias() != 0) return 1;
    if (test_open_bus() != 0) return 1;
    if (test_p3_subranges() != 0) return 1;
    if (test_fetch_fault() != 0) return 1;
    if (test_ocram_execution() != 0) return 1;
    if (test_rom_crossing() != 0) return 1;
    if (test_p0_repeats_and_area7() != 0) return 1;
    if (test_vram_aliases() != 0) return 1;
    if (test_stub_windows() != 0) return 1;
    if (test_stub_row_coverage() != 0) return 1;
    if (test_rtc() != 0) return 1;
    if (test_program_ccr() != 0) return 1;
    (void)puts("PASS: boot_map");
    return 0;
}
