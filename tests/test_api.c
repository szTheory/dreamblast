#include "dreamblast/dreamblast.h"
#include "../src/db_internal.h"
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
/* The program profile shares the scene integer forms but models no Maple or AICA device, so the
 * newer access helpers must report the generic fault exactly as the legacy MOV.L arms do. */
static int program_device_faults(void) {
    static const uint32_t addresses[] = {UINT32_C(0xa05f6c04), UINT32_C(0xa0700000)};
    db_machine *m = NULL;
    CHECK(db_create(DB_PROGRAM_PROFILE_ID, &m) == DB_OK && m != NULL);
    for (size_t i = 0U; i < sizeof(addresses) / sizeof(addresses[0]); ++i) {
        for (unsigned load = 0U; load < 2U; ++load) {
            uint16_t words[8] = {0};
            words[0] = UINT16_C(0xD001); /* mov.l @(4,pc),r0: the literal at word 4 */
            words[1] = load != 0U ? UINT16_C(0x8400) : UINT16_C(0x8000);
            words[4] = (uint16_t)(addresses[i] & UINT32_C(0xffff));
            words[5] = (uint16_t)(addresses[i] >> 16U);
            CHECK(db_load(m, (const uint8_t *)words, sizeof(words), DB_PROGRAM_ENTRY,
                          DB_PROGRAM_ENTRY) == DB_OK);
            db_run_result run;
            CHECK(db_run(m, 2U, &run) == DB_OK);
            CHECK(run.stop == (load != 0U ? DB_STOP_LOAD_FAULT : DB_STOP_STORE_FAULT));
            CHECK(run.retired == 1U && run.fault_address == addresses[i]);
        }
    }
    db_destroy(m);
    return 0;
}
static db_sector_status reader_one(void *context, uint32_t lba, db_sector_form form, uint8_t *out, size_t capacity) {
    (void)context; (void)lba; (void)form; (void)out; (void)capacity;
    return DB_SECTOR_IO_ERROR;
}
static db_sector_status reader_two(void *context, uint32_t lba, db_sector_form form, uint8_t *out, size_t capacity) {
    (void)context; (void)lba; (void)form; (void)out; (void)capacity;
    return DB_SECTOR_OUT_OF_RANGE;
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
    CHECK(program_device_faults() == 0);
    /* Revision 12 contract (earlier symbols kept): the boot BL=1 stop appended after the BIOS-vector stop. */
    CHECK(DB_API_REVISION == 12U && DB_STOP_BIOS_VECTOR == 10 && DB_STOP_BL1_EXCEPTION == 11);
    /* Revision 11 contract (earlier symbols kept): stop values, the serial drain stub and the three additive video symbols. */
    CHECK(DB_PIXEL_FORMAT_RGB555_LE == 2 && DB_FRAME_MAX_BYTES == UINT32_C(614400) &&
          strcmp(DB_VIDEO_PROFILE_ID, "dreamcast-direct-load-video") == 0 && DB_STOP_AICA_FAULT == 7 && DB_STOP_PROGRAM_RETURN == 8 && DB_STOP_SERIAL_FULL == 9);
    /* Revision 11 firmware symbols: the boot profile id and its sizes, and the two new calls. */
    CHECK(DB_BIOS_BYTES == UINT32_C(0x00200000) && DB_FLASH_BYTES == UINT32_C(0x00020000) &&
          DB_FLASH_BASE == UINT32_C(0x00200000) && DB_BOOT_RESET_PC == UINT32_C(0xa0000000) &&
          strcmp(DB_BOOT_PROFILE_ID, "dreamcast-bios-disc-boot") == 0);
    {
        db_status (*set_firmware)(db_machine *, const uint8_t *, const uint8_t *) = db_set_firmware;
        db_status (*get_counters)(const db_machine *, db_probe_counters *) = db_get_probe_counters;
        CHECK(set_firmware != NULL && get_counters != NULL);
    }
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
        /* The disc boot profile: declared values, a bounded image, serial drain, and no video, input or audio. */
        db_profile dp;
        CHECK(db_get_profile(DB_DISC_PROFILE_ID, &dp) == DB_OK && strcmp(dp.id, DB_DISC_PROFILE_ID) == 0);
        CHECK(dp.ram_base == DB_SCENE_RAM_BASE && dp.ram_size == DB_SCENE_RAM_SIZE && dp.entry == DB_PROGRAM_ENTRY);
        CHECK(dp.stack == DB_PROGRAM_STACK && dp.image_max == DB_DISC_IMAGE_MAX && dp.initial_vbr == UINT32_C(0x8c000000));
        CHECK(dp.initial_fpscr == UINT32_C(0x00040001) && dp.initial_pr == DB_PROGRAM_EXIT && dp.initial_sr == UINT32_C(0x400000f0));
        CHECK(dp.initial_gpr[15] == DB_PROGRAM_STACK && dp.max_budget == DB_MAX_BUDGET);
        db_machine *disc = NULL;
        CHECK(db_create(DB_DISC_PROFILE_ID, &disc) == DB_OK && disc != NULL);
        static uint8_t too_long[DB_DISC_IMAGE_MAX + 2U];
        CHECK(db_load(disc, too_long, sizeof(too_long), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_INVALID_ARGUMENT);
        CHECK(db_load(disc, guest, sizeof(guest), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
        ser = ser0;
        CHECK(db_drain_serial(disc, NULL, 0U, &ser) == DB_OK && ser.copied == 0U && ser.pending == 0U);
        db_framebuffer_snapshot fb; uint8_t fb_bytes[4]; db_scene_input in; memset(&in, 0, sizeof(in));
        db_audio_snapshot au; uint8_t au_bytes[16];
        CHECK(db_copy_framebuffer(disc, fb_bytes, sizeof(fb_bytes), &fb) == DB_UNSUPPORTED);
        CHECK(db_submit_input(disc, &in) == DB_UNSUPPORTED);
        CHECK(db_advance_audio(disc, 1U, au_bytes, sizeof(au_bytes), &au) == DB_UNSUPPORTED);
        db_destroy(disc);
    }
    {
        /* The reader-attach call: validation, atomic replacement, detach and nested use. */
        db_machine *gd_disc = NULL, *gd_scene = NULL;
        db_disc_layout good, bad;
        memset(&good, 0, sizeof(good));
        good.track_count = 2U;
        good.tracks[0] = (db_disc_track){1U, 0U, 100U, 1U};
        good.tracks[1] = (db_disc_track){2U, 100U, 50U, 0U};
        CHECK(db_create(DB_DISC_PROFILE_ID, &gd_disc) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &gd_scene) == DB_OK);
        CHECK(db_set_sector_reader(NULL, NULL, NULL, &good) == DB_INVALID_ARGUMENT);
        CHECK(db_set_sector_reader(gd_scene, reader_one, NULL, &good) == DB_UNSUPPORTED);
        CHECK(db_set_sector_reader(gd_scene, NULL, NULL, NULL) == DB_UNSUPPORTED);
        CHECK(db_set_sector_reader(gd_disc, NULL, NULL, NULL) == DB_OK && gd_disc->gd.read == NULL);
        {
            db_sector_read first = reader_one, second = reader_two;
            int token = 0;
            CHECK(db_set_sector_reader(gd_disc, first, &token, NULL) == DB_INVALID_ARGUMENT && gd_disc->gd.read == NULL);
            CHECK(db_set_sector_reader(gd_disc, first, &token, &good) == DB_OK && gd_disc->gd.read == first &&
                  gd_disc->gd.context == &token && gd_disc->gd.layout.track_count == 2U && gd_disc->gd.layout.tracks[1].start_lba == 100U);
            bad = good; bad.track_count = 0U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.track_count = DB_DISC_MAX_TRACKS + 1U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.tracks[1].start_lba = 99U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.tracks[1].number = 1U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.tracks[0].number = 0U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.tracks[1].number = 100U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.tracks[1].data = 2U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.tracks[1].sector_count = UINT32_C(0xFFFFFF);
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            bad = good; bad.tracks[1].start_lba = UINT32_MAX; bad.tracks[1].sector_count = 2U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &bad) == DB_INVALID_ARGUMENT);
            /* every failed call left the first reader, its context and layout in place */
            CHECK(gd_disc->gd.read == first && gd_disc->gd.context == &token && gd_disc->gd.layout.track_count == 2U &&
                  memcmp(&gd_disc->gd.layout.tracks[0], &good.tracks[0], sizeof(good.tracks[0])) == 0);
            /* a successful replace resets the request and the ready state */
            gd_disc->gd.ready = 1U; gd_disc->gd.outstanding = 7U; gd_disc->gd.state = 2U; gd_disc->gd.count = 5U;
            CHECK(db_set_sector_reader(gd_disc, second, NULL, &good) == DB_OK && gd_disc->gd.read == second &&
                  gd_disc->gd.ready == 0U && gd_disc->gd.outstanding == 0U && gd_disc->gd.state == 0U && gd_disc->gd.count == 0U);
            /* nested use from inside the reader is refused and changes nothing */
            gd_disc->gd.in_reader = 1U; gd_disc->gd.ready = 1U;
            CHECK(db_set_sector_reader(gd_disc, first, &token, &good) == DB_INVALID_ARGUMENT &&
                  db_set_sector_reader(gd_disc, NULL, NULL, NULL) == DB_INVALID_ARGUMENT &&
                  gd_disc->gd.read == second && gd_disc->gd.ready == 1U);
            gd_disc->gd.in_reader = 0U;
            CHECK(db_set_sector_reader(gd_disc, NULL, NULL, NULL) == DB_OK && gd_disc->gd.read == NULL &&
                  gd_disc->gd.context == NULL && gd_disc->gd.layout.track_count == 0U && gd_disc->gd.ready == 0U);
        }
        db_destroy(gd_disc); db_destroy(gd_scene);
    }
    db_destroy(m); db_destroy(NULL);
    puts("PASS: api_contract profile, copied ownership, bounded work/access and refusal continuation");
    return 0;
}
