#include "dreamblast/dreamblast.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
static const uint8_t guest[] = {0x14,0xe1,0x16,0xe2,0x13,0x63,0x2c,0x33,0x32,0x20,0x09,0x00};
static int same(const db_machine *m, const db_snapshot *s, const uint8_t *ram) {
    db_snapshot now; uint8_t bytes[DB_RAM_SIZE];
    return db_inspect(m, &now) == DB_OK && db_read_memory(m, DB_RAM_BASE, bytes, sizeof(bytes)) == DB_OK &&
        memcmp(s->gpr, now.gpr, sizeof(now.gpr)) == 0 && s->pc == now.pc &&
        s->loaded == now.loaded && s->retired == now.retired &&
        s->pending_branch == now.pending_branch && s->branch_target == now.branch_target &&
        memcmp(bytes, ram, sizeof(bytes)) == 0;
}
/* Device ranges belong only to the scene profile. Construct addresses through
 * the diagnostic mailbox so this control uses its original instruction set. */
static int diagnostic_device_faults(db_machine *m) {
    static const uint32_t addresses[] = {
        UINT32_C(0xa05f6c04), UINT32_C(0xa0700000), UINT32_C(0xa0800000)
    };
    for (size_t i = 0U; i < sizeof(addresses) / sizeof(addresses[0]); ++i) {
        for (unsigned load = 0U; load < 2U; ++load) {
            uint8_t image[24] = {0x02U, 0x61U, 0x22U, 0x21U};
            if (load != 0U) { image[2] = 0x12U; image[3] = 0x62U; }
            for (unsigned byte = 0U; byte < 4U; ++byte)
                image[20U + byte] = (uint8_t)(addresses[i] >> (byte * 8U));
            CHECK(db_load(m, image, sizeof(image), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
            db_run_result run;
            CHECK(db_run(m, 1U, &run) == DB_OK && run.stop == DB_STOP_BUDGET);
            db_snapshot before;
            uint8_t ram[DB_RAM_SIZE];
            CHECK(db_inspect(m, &before) == DB_OK && before.gpr[1] == addresses[i]);
            CHECK(db_read_memory(m, DB_RAM_BASE, ram, sizeof(ram)) == DB_OK);
            CHECK(db_run(m, 1U, &run) == DB_OK && run.retired == 0U &&
                run.pc == DB_RAM_BASE + 2U && run.fault_address == addresses[i] &&
                run.stop == (load != 0U ? DB_STOP_LOAD_FAULT : DB_STOP_STORE_FAULT));
            CHECK(same(m, &before, ram));
        }
    }
    return 0;
}
int main(void) {
    db_profile p; CHECK(db_get_profile(DB_PROFILE_ID, &p) == DB_OK);
    CHECK(strcmp(p.id, DB_PROFILE_ID) == 0 && strcmp(p.work_unit, "retired-instruction") == 0);
    CHECK(p.ram_base == DB_RAM_BASE && p.ram_size == 256U && p.entry == DB_RAM_BASE);
    CHECK(p.stack == DB_RAM_BASE + 252U && p.mailbox == DB_MAILBOX && p.max_budget == DB_MAX_BUDGET);
    CHECK(p.little_endian == 1U && strstr(p.unsupported, "FPU") != NULL && strstr(p.unsupported, "video") != NULL);
    db_profile before_profile = p;
    CHECK(db_get_profile("unknown", &p) == DB_UNSUPPORTED && memcmp(&p, &before_profile, sizeof(p)) == 0);
    CHECK(db_get_profile(NULL, &p) == DB_INVALID_ARGUMENT && db_get_profile(DB_PROFILE_ID, NULL) == DB_INVALID_ARGUMENT);
    db_machine *m = NULL; CHECK(db_create("unknown", &m) == DB_UNSUPPORTED && m == NULL);
    CHECK(db_create(DB_PROFILE_ID, NULL) == DB_INVALID_ARGUMENT);
    CHECK(db_create(DB_PROFILE_ID, &m) == DB_OK && m != NULL);
    db_snapshot s; uint8_t ram[DB_RAM_SIZE];
    CHECK(db_inspect(m, &s) == DB_OK && s.pc == DB_RAM_BASE && s.retired == 0U && s.loaded == 0U);
    for (unsigned i = 0U; i < 16U; ++i) CHECK(s.gpr[i] == p.initial_gpr[i]);
    CHECK(db_read_memory(m, DB_RAM_BASE, ram, sizeof(ram)) == DB_OK);
    for (size_t i = 0U; i < sizeof(ram); ++i) CHECK(ram[i] == 0U);
    db_run_result r; memset(&r, 0xa5, sizeof(r)); db_run_result sentinel = r;
    CHECK(db_run(m, 0U, &r) == DB_INVALID_ARGUMENT && memcmp(&r, &sentinel, sizeof(r)) == 0);
    uint8_t copy[sizeof(guest)]; memcpy(copy, guest, sizeof(copy));
    CHECK(db_load(m, copy, sizeof(copy), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    memset(copy, 0xff, sizeof(copy)); /* Load copied caller bytes. */
    CHECK(db_run(m, 4U, &r) == DB_OK && r.retired == 4U && r.stop == DB_STOP_BUDGET);
    CHECK(db_inspect(m, &s) == DB_OK && s.gpr[3] == 42U && s.pc == DB_RAM_BASE + 8U);
    CHECK(db_read_memory(m, DB_RAM_BASE, ram, sizeof(ram)) == DB_OK && ram[20] == 0U);
    const db_snapshot saved = s;
    CHECK(db_load(m, guest, 0U, DB_RAM_BASE, DB_RAM_BASE) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, 3U, DB_RAM_BASE, DB_RAM_BASE) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, 258U, DB_RAM_BASE, DB_RAM_BASE) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, NULL, 2U, DB_RAM_BASE, DB_RAM_BASE) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, sizeof(guest), DB_RAM_BASE + 1U, DB_RAM_BASE + 2U) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, sizeof(guest), DB_RAM_BASE, DB_RAM_BASE + 1U) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, sizeof(guest), DB_RAM_BASE, DB_RAM_BASE + 12U) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, sizeof(guest), DB_RAM_BASE + 250U, DB_RAM_BASE + 250U) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, sizeof(guest), UINT32_MAX - 1U, UINT32_MAX - 1U) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_load(m, guest, sizeof(guest), 0U, 0U) == DB_INVALID_ARGUMENT && same(m, &saved, ram));
    CHECK(db_run(m, DB_MAX_BUDGET + 1U, &r) == DB_LIMIT_EXCEEDED && same(m, &saved, ram));
    CHECK(db_run(m, 0U, &r) == DB_OK && r.retired == 0U && same(m, &saved, ram));
    CHECK(db_run(m, 2U, &r) == DB_OK && r.retired == 2U && r.cumulative_retired == 6U);
    CHECK(db_read_memory(m, DB_MAILBOX, ram, 4U) == DB_OK && ram[0] == 42U && ram[1] == 0U && ram[2] == 0U && ram[3] == 0U);
    CHECK(saved.gpr[3] == 42U && saved.pc == DB_RAM_BASE + 8U && saved.retired == 4U);
    memset(ram, 0x5a, sizeof(ram));
    CHECK(db_read_memory(m, DB_RAM_BASE - 1U, ram, 1U) == DB_INVALID_ARGUMENT && ram[0] == 0x5a);
    CHECK(db_read_memory(m, DB_RAM_BASE + DB_RAM_SIZE, ram, 1U) == DB_INVALID_ARGUMENT && ram[0] == 0x5a);
    CHECK(db_read_memory(m, UINT32_MAX, ram, SIZE_MAX) == DB_INVALID_ARGUMENT && ram[0] == 0x5a);
    CHECK(db_read_memory(m, DB_RAM_BASE + DB_RAM_SIZE, NULL, 0U) == DB_OK);
    CHECK(db_read_memory(m, DB_RAM_BASE, NULL, 1U) == DB_INVALID_ARGUMENT);
    const uint8_t unknown[] = {0xff,0xff};
    CHECK(db_load(m, unknown, sizeof(unknown), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    CHECK(db_run(m, 1U, &r) == DB_OK && r.stop == DB_STOP_UNSUPPORTED_OPCODE && r.retired == 0U && r.pc == DB_RAM_BASE && r.opcode == 0xffffU);
    const uint8_t edge[] = {0x09,0x00};
    CHECK(db_load(m, edge, sizeof(edge), DB_RAM_BASE + 254U, DB_RAM_BASE + 254U) == DB_OK);
    CHECK(db_run(m, 2U, &r) == DB_OK && r.stop == DB_STOP_FETCH_FAULT && r.retired == 1U && r.pc == DB_RAM_BASE + 256U && r.fault_address == r.pc);
    /* MOV #-1,R1; MOV.L R1,@R1: store is unaligned/outside and cannot retire. */
    const uint8_t bad_store[] = {0xff,0xe1,0x12,0x21};
    CHECK(db_load(m, bad_store, sizeof(bad_store), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    CHECK(db_run(m, 2U, &r) == DB_OK && r.stop == DB_STOP_STORE_FAULT && r.retired == 1U && r.pc == DB_RAM_BASE + 2U && r.fault_address == UINT32_MAX);
    CHECK(db_inspect(m, &s) == DB_OK && s.gpr[1] == UINT32_MAX);
    /* MOV #0,R1; MOV.L R1,@R1: aligned but outside mapping. */
    const uint8_t outside[] = {0x00,0xe1,0x12,0x21};
    CHECK(db_load(m, outside, sizeof(outside), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    CHECK(db_run(m, 2U, &r) == DB_OK && r.stop == DB_STOP_STORE_FAULT && r.retired == 1U && r.fault_address == 0U);
    /* R0 starts aligned inside RAM; add1 creates an in-range misaligned store. */
    const uint8_t unaligned[] = {0x01,0xe1,0x1c,0x30,0x32,0x20};
    CHECK(db_load(m, unaligned, sizeof(unaligned), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    CHECK(db_run(m, 3U, &r) == DB_OK && r.stop == DB_STOP_STORE_FAULT && r.retired == 2U && r.fault_address == DB_MAILBOX + 1U);
    CHECK(db_inspect(NULL, &s) == DB_INVALID_ARGUMENT && db_inspect(m, NULL) == DB_INVALID_ARGUMENT);
    CHECK(db_run(m, 1U, NULL) == DB_INVALID_ARGUMENT);
    CHECK(db_load(NULL, guest, sizeof(guest), DB_RAM_BASE, DB_RAM_BASE) == DB_INVALID_ARGUMENT);
    CHECK(db_reset(NULL) == DB_INVALID_ARGUMENT);
    db_machine *empty = NULL; CHECK(db_create(DB_PROFILE_ID, &empty) == DB_OK);
    CHECK(db_inspect(empty, &s) == DB_OK && db_read_memory(empty, DB_RAM_BASE, ram, sizeof(ram)) == DB_OK);
    CHECK(db_reset(empty) == DB_INVALID_ARGUMENT && same(empty, &s, ram)); db_destroy(empty);
    CHECK(db_load(m, guest, sizeof(guest), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    CHECK(db_run(m, 6U, &r) == DB_OK && db_reset(m) == DB_OK);
    CHECK(db_inspect(m, &s) == DB_OK && s.pc == DB_RAM_BASE && s.retired == 0U && s.pending_branch == 0U);
    CHECK(db_read_memory(m, DB_RAM_BASE, ram, sizeof(ram)) == DB_OK);
    CHECK(memcmp(ram, guest, sizeof(guest)) == 0);
    for(size_t i=sizeof(guest); i<sizeof(ram); ++i) CHECK(ram[i] == 0U);
    CHECK(db_run(m, 6U, &r) == DB_OK && db_read_memory(m, DB_MAILBOX, ram, 4U) == DB_OK && ram[0] == 42U);
    /* Retain a non-default load AND an entry that skips the first instruction. */
    CHECK(db_load(m, guest, sizeof(guest), DB_RAM_BASE + 32U, DB_RAM_BASE + 34U) == DB_OK);
    CHECK(db_run(m, 5U, &r) == DB_OK && db_read_memory(m, DB_MAILBOX, ram, 4U) == DB_OK && ram[0] == 22U);
    uint8_t replacement[sizeof(guest)]; memset(replacement, 0xff, sizeof(replacement));
    CHECK(db_load(m, replacement, sizeof(replacement), DB_RAM_BASE + 32U, DB_RAM_BASE + 44U) == DB_INVALID_ARGUMENT);
    CHECK(db_reset(m) == DB_OK && db_inspect(m, &s) == DB_OK && s.pc == DB_RAM_BASE + 34U && s.retired == 0U);
    CHECK(db_run(m, 5U, &r) == DB_OK && db_read_memory(m, DB_MAILBOX, ram, 4U) == DB_OK && ram[0] == 22U);
    const uint8_t branch[] = {0x01,0xa0,0x05,0xe1,0x09,0xe1,0x0b,0xe2};
    CHECK(db_load(m, branch, sizeof(branch), DB_RAM_BASE, DB_RAM_BASE) == DB_OK && db_run(m, 1U, &r) == DB_OK);
    CHECK(db_inspect(m, &s) == DB_OK && s.pending_branch == 1U);
    CHECK(db_reset(m) == DB_OK && db_inspect(m, &s) == DB_OK && s.pending_branch == 0U && s.branch_target == 0U && s.retired == 0U);
    CHECK(db_run(m, 3U, &r) == DB_OK && db_inspect(m, &s) == DB_OK && s.gpr[1] == 5U && s.gpr[2] == 11U);
    CHECK(diagnostic_device_faults(m) == 0);
    /* Revision 8 contract: stop values, the serial drain stub and the three additive video symbols. */
    CHECK(DB_API_REVISION == 8U && DB_PIXEL_FORMAT_RGB555_LE == 2 && DB_FRAME_MAX_BYTES == UINT32_C(614400) &&
          strcmp(DB_VIDEO_PROFILE_ID, "dreamcast-direct-load-video") == 0 && DB_STOP_AICA_FAULT == 7 && DB_STOP_PROGRAM_RETURN == 8 && DB_STOP_SERIAL_FULL == 9);
    {
        db_serial_snapshot ser = {1U, 2U, 3U, 4U, 5U}; const db_serial_snapshot ser0 = ser; uint8_t sink = 0xa5U;
        db_machine *loaded_scene = NULL;
        CHECK(db_drain_serial(NULL, NULL, 0U, &ser) == DB_INVALID_ARGUMENT && memcmp(&ser, &ser0, sizeof(ser)) == 0);
        CHECK(db_drain_serial(m, NULL, 0U, NULL) == DB_INVALID_ARGUMENT);
        CHECK(db_drain_serial(m, NULL, 1U, &ser) == DB_INVALID_ARGUMENT && memcmp(&ser, &ser0, sizeof(ser)) == 0);
        CHECK(db_drain_serial(m, &sink, 1U, &ser) == DB_UNSUPPORTED && memcmp(&ser, &ser0, sizeof(ser)) == 0 && sink == 0xa5U);
        CHECK(db_drain_serial(m, NULL, 0U, &ser) == DB_UNSUPPORTED && memcmp(&ser, &ser0, sizeof(ser)) == 0);
        CHECK(db_create(DB_SCENE_PROFILE_ID, &loaded_scene) == DB_OK);
        CHECK(db_load(loaded_scene, guest, sizeof(guest), DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
        CHECK(db_drain_serial(loaded_scene, NULL, 0U, &ser) == DB_UNSUPPORTED && memcmp(&ser, &ser0, sizeof(ser)) == 0);
        db_destroy(loaded_scene);
        /* The ELF profile shares the program profile's device map, so transmit capture drains. */
        db_machine *loaded_elf = NULL;
        CHECK(db_create(DB_ELF_PROFILE_ID, &loaded_elf) == DB_OK);
        CHECK(db_load(loaded_elf, guest, sizeof(guest), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
        ser = ser0;
        CHECK(db_drain_serial(loaded_elf, NULL, 0U, &ser) == DB_OK &&
              ser.copied == 0U && ser.pending == 0U && ser.bit_rate_register == 0U &&
              ser.start_offset == 0U && ser.end_offset == 0U);
        db_destroy(loaded_elf);
    }
    db_destroy(m); db_destroy(NULL);
    puts("PASS: api_contract profile, copied ownership, bounded work/access and refusal continuation");
    return 0;
}
