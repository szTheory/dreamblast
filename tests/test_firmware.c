/* Firmware-boundary check for the boot profile. It attaches a generated 2 MiB BIOS and 128 KiB
 * flash as bounded spans, proves the attach contract, all six ROM/flash aliases, the named
 * store and read stops, the reset behavior and the counter determinism, and reads the mapped
 * bytes back through the public API.
 *
 * Usage: db-probe-firmware
 * Output lines: one PASS line. A failed case prints FAIL case=NAME and exits non-zero. */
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

/* Reads the first bytes of a mapped span and compares them with the source. */
static int span_equals(const db_machine *machine, uint32_t address, const uint8_t *expected, size_t length) {
    uint8_t got[64];
    if (length > sizeof(got) || db_read_memory(machine, address, got, length) != DB_OK) return 0;
    return memcmp(got, expected, length) == 0;
}

static int attach_contract(void) {
    db_machine *machine = NULL;
    db_profile profile;
    CASE("profile-fields", db_get_profile(DB_BOOT_PROFILE_ID, &profile) == DB_OK &&
         strcmp(profile.id, DB_BOOT_PROFILE_ID) == 0 && profile.entry == DB_BOOT_RESET_PC &&
         profile.ram_base == DB_SCENE_RAM_BASE && profile.ram_size == DB_SCENE_RAM_SIZE);
    /* The boot profile accepts and records cache-array writes only; the public description must keep
     * an explicit cache-limitation token rather than claiming caches are modeled. */
    CASE("profile-cache-limitation", strstr(profile.unsupported, "cache-hit-semantics") != NULL);
    CASE("create", db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    db_snapshot state;
    CASE("create-unloaded", db_inspect(machine, &state) == DB_OK && state.loaded == 0U &&
         state.pc == DB_BOOT_RESET_PC);
    db_run_result run;
    CASE("run-before-attach", db_run(machine, 1U, &run) == DB_INVALID_ARGUMENT);

    CASE("null-machine", db_set_firmware(NULL, bios, flash) == DB_INVALID_ARGUMENT);
    CASE("nested", (machine->firmware_attach = 1U, db_set_firmware(machine, bios, flash) == DB_INVALID_ARGUMENT) &&
         machine->firmware_attach == 1U);
    machine->firmware_attach = 0U;
    CASE("one-null", db_set_firmware(machine, bios, NULL) == DB_INVALID_ARGUMENT &&
         machine->firmware_present == 0U && machine->state.loaded == 0U);
    CASE("attach", db_set_firmware(machine, bios, flash) == DB_OK);
    CASE("attach-loaded", db_inspect(machine, &state) == DB_OK && state.loaded == 1U &&
         state.pc == DB_BOOT_RESET_PC && machine->firmware_present == 1U);
    /* The boot profile has no host image: a direct load must not replace the firmware reset entry. */
    CASE("boot-load-refused", db_load(machine, bios, 2U, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE) == DB_INVALID_ARGUMENT &&
         db_inspect(machine, &state) == DB_OK && state.loaded == 1U && state.pc == DB_BOOT_RESET_PC);
    CASE("read-p2", span_equals(machine, DB_BOOT_RESET_PC, bios, 16U));
    db_destroy(machine);

    db_machine *scene = NULL;
    CASE("scene-create", db_create(DB_SCENE_PROFILE_ID, &scene) == DB_OK);
    CASE("scene-refused", db_set_firmware(scene, bios, flash) == DB_UNSUPPORTED &&
         db_set_firmware(scene, NULL, NULL) == DB_UNSUPPORTED);
    db_destroy(scene);
    return 0;
}

/* The six aliases of the two firmware ranges, and the declared open bus for the P3 ROM/flash and
 * unmapped P4 addresses. */
static int firmware_map(void) {
    db_machine *machine = NULL;
    CASE("map-create", db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK &&
         db_set_firmware(machine, bios, flash) == DB_OK);
    static const uint32_t rom_forms[3] = {UINT32_C(0x00000000), UINT32_C(0x80000000), UINT32_C(0xa0000000)};
    static const uint32_t flash_forms[3] = {UINT32_C(0x00200000), UINT32_C(0x80200000), UINT32_C(0xa0200000)};
    for (unsigned i = 0U; i < 3U; ++i) {
        CASE("rom-alias", span_equals(machine, rom_forms[i], bios, 16U));
        CASE("flash-alias", span_equals(machine, flash_forms[i], flash, 16U));
    }
    /* P3 ROM/flash and the unmapped P4 window are the declared open bus: a data read returns 0. */
    static const uint8_t zeros[16] = {0U};
    static const uint32_t open_bus_forms[3] = {UINT32_C(0xc0000000), UINT32_C(0xc0200000), UINT32_C(0xe0000000)};
    for (unsigned i = 0U; i < 3U; ++i)
        CASE("open-bus", span_equals(machine, open_bus_forms[i], zeros, sizeof(zeros)));
    db_destroy(machine);
    return 0;
}

/* A store to firmware is a named stop that leaves every counter unchanged; a flash read is counted
 * and a ROM read is not. */
static int store_and_count(void) {
    db_machine *machine = NULL;
    CASE("count-create", db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK &&
         db_set_firmware(machine, bios, flash) == DB_OK);
    int index = -1;
    db_memory_kind kind = resolve_memory(machine, UINT32_C(0xa0000000), 4U, 4U, 1, 1, &index);
    db_stop fault = DB_STOP_BUDGET;
    CASE("store-rom-kind", kind == DB_MEMORY_ROM && index == 0);
    CASE("store-rom-stops", write_bus(machine, kind, UINT32_C(0xa0000000), 4U, index, 0U, &fault) == 0 &&
         fault == DB_STOP_STORE_FAULT);
    kind = resolve_memory(machine, UINT32_C(0xa0200000), 4U, 4U, 1, 1, &index);
    fault = DB_STOP_BUDGET;
    const uint32_t writes_before = machine->counters.flash_writes;
    CASE("store-flash-kind", kind == DB_MEMORY_FLASH && index == 0);
    CASE("store-flash-stops", write_bus(machine, kind, UINT32_C(0xa0200000), 4U, index, 0U, &fault) == 0 &&
         fault == DB_STOP_STORE_FAULT && machine->counters.flash_writes == writes_before);

    const uint32_t reads_before = machine->counters.flash_reads;
    uint8_t got[16];
    CASE("rom-read-uncounted", db_read_memory(machine, UINT32_C(0x80000000), got, sizeof(got)) == DB_OK &&
         memcmp(got, bios, sizeof(got)) == 0 && machine->counters.flash_reads == reads_before);
    CASE("flash-read-counts", db_read_memory(machine, UINT32_C(0x80200000), got, sizeof(got)) == DB_OK &&
         memcmp(got, flash, sizeof(got)) == 0 && machine->counters.flash_reads == reads_before + 1U);
    db_destroy(machine);
    return 0;
}

/* Attach copies; a failed one-NULL call changes nothing; reset keeps the firmware; detach unloads. */
static int copy_reset_detach(void) {
    db_machine *machine = NULL;
    CASE("state-create", db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK &&
         db_set_firmware(machine, bios, flash) == DB_OK);
    const uint8_t original = bios[0];
    bios[0] = (uint8_t)(original ^ 0xffU);
    uint8_t byte = 0U;
    CASE("attach-copies-byte", db_read_memory(machine, DB_BOOT_RESET_PC, &byte, 1U) == DB_OK && byte == original);
    bios[0] = original;

    db_snapshot before, after;
    CASE("state-before", db_inspect(machine, &before) == DB_OK);
    uint8_t rom_before[16];
    CASE("rom-before", db_read_memory(machine, DB_BOOT_RESET_PC, rom_before, sizeof(rom_before)) == DB_OK);
    CASE("failed-one-null", db_set_firmware(machine, NULL, flash) == DB_INVALID_ARGUMENT);
    CASE("failed-unchanged", db_inspect(machine, &after) == DB_OK &&
         memcmp(&before, &after, sizeof(before)) == 0 &&
         span_equals(machine, DB_BOOT_RESET_PC, rom_before, sizeof(rom_before)));

    CASE("reset", db_reset(machine) == DB_OK);
    CASE("reset-state", db_inspect(machine, &after) == DB_OK && after.loaded == 1U && after.pc == DB_BOOT_RESET_PC);
    CASE("reset-firmware", span_equals(machine, DB_BOOT_RESET_PC, bios, 16U));

    CASE("detach", db_set_firmware(machine, NULL, NULL) == DB_OK && machine->firmware_present == 0U);
    db_run_result run;
    CASE("detach-run", db_run(machine, 1U, &run) == DB_INVALID_ARGUMENT);
    CASE("detach-read", db_read_memory(machine, DB_BOOT_RESET_PC, &byte, 1U) == DB_INVALID_ARGUMENT);
    CASE("detach-reset", db_reset(machine) == DB_INVALID_ARGUMENT);
    CASE("reattach", db_set_firmware(machine, bios, flash) == DB_OK &&
         span_equals(machine, DB_BOOT_RESET_PC, bios, 16U));
    db_destroy(machine);
    return 0;
}

/* The factory record the BIOS reads at 0x1A000 and its mirror at 0x1A0A0: retail machine codes,
 * region/language/broadcast digits, the machine name, a console ID, the byte and ID sums, and the
 * machine type/version. The full recipe is generated in tools/bios_image.py; this case writes a
 * known record directly and reads it back through the public API at its declared offsets. */
static int factory_record(void) {
    static uint8_t known[DB_FLASH_BYTES];
    static const uint8_t console_id[6] = {0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U};
    uint8_t record[0x60];
    memset(known, 0xff, sizeof(known));
    memset(record, 0xff, sizeof(record));
    record[0x00] = '0';
    record[0x01] = '0';
    record[0x02] = '2';  /* country: Europe */
    record[0x03] = '1';  /* language: English */
    record[0x04] = '1';  /* broadcast: PAL */
    memset(record + 0x05, 0x20, 32U);
    memcpy(record + 0x05, "Dreamcast", 9U);
    memcpy(record + 0x58, console_id, sizeof(console_id));
    unsigned factory_sum = 0U;
    for (unsigned i = 0U; i < 0x55U; ++i) factory_sum += record[i];
    unsigned id_sum = 0U;
    for (unsigned i = 0U; i < 6U; ++i) id_sum += console_id[i];
    record[0x55] = (uint8_t)factory_sum;
    record[0x56] = (uint8_t)~id_sum;
    record[0x57] = (uint8_t)id_sum;
    record[0x5E] = 0xffU;  /* machine_type: Dreamcast */
    record[0x5F] = 0xfeU;  /* machine_version: VA1 */
    memcpy(known + 0x1A000U, record, sizeof(record));
    memcpy(known + 0x1A0A0U, record, sizeof(record));

    db_machine *machine = NULL;
    CASE("factory-create", db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK &&
         db_set_firmware(machine, bios, known) == DB_OK);
    uint8_t got[0x60];
    CASE("factory-record0", db_read_memory(machine, UINT32_C(0x0021A000), got, sizeof(got)) == DB_OK &&
         memcmp(got, record, sizeof(record)) == 0);
    CASE("factory-mirror", db_read_memory(machine, UINT32_C(0x0021A0A0), got, sizeof(got)) == DB_OK &&
         memcmp(got, record, sizeof(record)) == 0);
    CASE("factory-codes", got[0x00] == '0' && got[0x01] == '0');
    CASE("factory-region", got[0x02] == '2' && got[0x03] == '1' && got[0x04] == '1');
    CASE("factory-name", memcmp(got + 0x05, "Dreamcast", 9U) == 0 && got[0x0E] == 0x20U);
    CASE("factory-console-id", memcmp(got + 0x58, console_id, sizeof(console_id)) == 0);
    CASE("factory-sums", got[0x55] == (uint8_t)factory_sum && got[0x57] == (uint8_t)id_sum &&
         got[0x56] == (uint8_t)~id_sum);
    CASE("factory-type-version", got[0x5E] == 0xffU && got[0x5F] == 0xfeU);
    db_destroy(machine);
    return 0;
}

/* read_bus serves the mapped firmware data path that Phase 43 executes through. */
static int read_bus_contract(void) {
    db_machine *machine = NULL;
    CASE("bus-create", db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK &&
         db_set_firmware(machine, bios, flash) == DB_OK);
    int index = -1;
    db_memory_kind kind = resolve_memory(machine, UINT32_C(0xa0000000), 4U, 4U, 1, 1, &index);
    const uint32_t rom_expected = (uint32_t)bios[0] | ((uint32_t)bios[1] << 8U) |
        ((uint32_t)bios[2] << 16U) | ((uint32_t)bios[3] << 24U);
    CASE("bus-rom-kind", kind == DB_MEMORY_ROM);
    CASE("bus-rom", read_bus(machine, kind, UINT32_C(0xa0000000), 4U, index) == rom_expected &&
         machine->counters.flash_reads == 0U);
    kind = resolve_memory(machine, UINT32_C(0xa0200000), 4U, 4U, 1, 1, &index);
    const uint32_t flash_expected = (uint32_t)flash[0] | ((uint32_t)flash[1] << 8U) |
        ((uint32_t)flash[2] << 16U) | ((uint32_t)flash[3] << 24U);
    CASE("bus-flash-kind", kind == DB_MEMORY_FLASH);
    CASE("bus-flash", read_bus(machine, kind, UINT32_C(0xa0200000), 4U, index) == flash_expected &&
         machine->counters.flash_reads == 1U);
    db_destroy(machine);
    return 0;
}

/* The counter call: deterministic, refusal-first, cleared by reset and available only on boot. */
static int counter_contract(void) {
    db_machine *machine = NULL;
    CASE("counter-create", db_create(DB_BOOT_PROFILE_ID, &machine) == DB_OK &&
         db_set_firmware(machine, bios, flash) == DB_OK);
    /* The boot profile maps the SCIF2 registers as accepted-and-recorded stub bytes and does not
     * capture serial, so the drain call is refused and leaves the snapshot unchanged. */
    db_serial_snapshot serial;
    memset(&serial, 0xa5, sizeof(serial));
    const db_serial_snapshot serial_untouched = serial;
    CASE("serial-drain", db_drain_serial(machine, NULL, 0U, &serial) == DB_UNSUPPORTED &&
         memcmp(&serial, &serial_untouched, sizeof(serial)) == 0);
    db_probe_counters first, second;
    memset(&first, 0xa5, sizeof(first));
    const db_probe_counters untouched = first;
    CASE("counter-null-machine", db_get_probe_counters(NULL, &first) == DB_INVALID_ARGUMENT &&
         memcmp(&first, &untouched, sizeof(first)) == 0);
    CASE("counter-null-out", db_get_probe_counters(machine, NULL) == DB_INVALID_ARGUMENT);
    CASE("counter-first", db_get_probe_counters(machine, &first) == DB_OK);
    CASE("counter-second", db_get_probe_counters(machine, &second) == DB_OK &&
         memcmp(&first, &second, sizeof(first)) == 0);
    uint8_t got[16];
    CASE("counter-flash-read", db_read_memory(machine, UINT32_C(0xa0200000), got, sizeof(got)) == DB_OK);
    CASE("counter-changed", db_get_probe_counters(machine, &first) == DB_OK && first.flash_reads == 1U);
    CASE("counter-reset", db_reset(machine) == DB_OK);
    db_probe_counters zero;
    memset(&zero, 0, sizeof(zero));
    CASE("counter-zeroed", db_get_probe_counters(machine, &first) == DB_OK &&
         memcmp(&first, &zero, sizeof(zero)) == 0);
    db_destroy(machine);

    db_machine *scene = NULL;
    CASE("counter-scene", db_create(DB_SCENE_PROFILE_ID, &scene) == DB_OK);
    db_probe_counters sentinel, sentinel_before;
    memset(&sentinel, 0x5a, sizeof(sentinel));
    sentinel_before = sentinel;
    CASE("counter-unsupported", db_get_probe_counters(scene, &sentinel) == DB_UNSUPPORTED &&
         memcmp(&sentinel, &sentinel_before, sizeof(sentinel)) == 0);
    db_destroy(scene);
    return 0;
}

int main(void) {
    fill(bios, sizeof(bios), 31U, 7U);
    fill(flash, sizeof(flash), 17U, 3U);
    if (attach_contract() != 0) return 1;
    if (firmware_map() != 0) return 1;
    if (store_and_count() != 0) return 1;
    if (copy_reset_detach() != 0) return 1;
    if (factory_record() != 0) return 1;
    if (read_bus_contract() != 0) return 1;
    if (counter_contract() != 0) return 1;
    (void)puts("PASS: probe_firmware_boundary");
    return 0;
}
