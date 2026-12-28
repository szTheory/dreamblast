/* Same-source private boundary probe: no public state setter or test ABI. */
#include "../src/dreamblast.c"
#include <stdio.h>
#include "../src/db_cpu.c"
#include "../src/db_fpu.c"
#include "../src/db_holly.c"
#include "../src/db_gd_sys.c"
#include "../src/db_gd_g1.c"
#include "../src/db_boot.c"
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(void) {
    db_machine *machine = NULL;
    const uint8_t nop[] = {0x09U, 0x00U};
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK);
    CHECK(db_load(machine, nop, sizeof(nop), DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    machine->audio_sample_position = UINT64_MAX - UINT64_C(1);
    uint8_t output[8], saved_output[8];
    db_audio_snapshot metadata, saved_metadata;
    memset(output, 0xa5, sizeof(output));
    memcpy(saved_output, output, sizeof(output));
    memset(&metadata, 0x5a, sizeof(metadata));
    memcpy(&saved_metadata, &metadata, sizeof(metadata));
    unsigned char saved_machine[sizeof(*machine)];
    memcpy(saved_machine, machine, sizeof(*machine));
    CHECK(db_advance_audio(machine, 2U, output, sizeof(output), &metadata) == DB_LIMIT_EXCEEDED);
    CHECK(memcmp(output, saved_output, sizeof(output)) == 0 &&
        memcmp(&metadata, &saved_metadata, sizeof(metadata)) == 0 &&
        memcmp(machine, saved_machine, sizeof(*machine)) == 0);
    CHECK(db_advance_audio(machine, 1U, output, sizeof(output), &metadata) == DB_OK &&
        metadata.start_sample == UINT64_MAX - UINT64_C(1) && metadata.end_sample == UINT64_MAX);
    CHECK(output[0] == 0U && output[1] == 0U && output[2] == 0U && output[3] == 0U && output[4] == 0xa5U);
    memcpy(saved_output, output, sizeof(output));
    memcpy(&saved_metadata, &metadata, sizeof(metadata));
    memcpy(saved_machine, machine, sizeof(*machine));
    CHECK(db_advance_audio(machine, 1U, output, sizeof(output), &metadata) == DB_LIMIT_EXCEEDED);
    CHECK(memcmp(output, saved_output, sizeof(output)) == 0 &&
        memcmp(&metadata, &saved_metadata, sizeof(metadata)) == 0 &&
        memcmp(machine, saved_machine, sizeof(*machine)) == 0);
    CHECK(db_advance_audio(machine, 0U, NULL, 0U, &metadata) == DB_OK &&
        metadata.frames == 0U && metadata.bytes == 0U &&
        metadata.start_sample == UINT64_MAX && metadata.end_sample == UINT64_MAX);
    CHECK(db_reset(machine) == DB_OK && machine->audio_sample_position == 0U);
    db_destroy(machine);
    puts("PASS: audio sample counter boundary is atomic and zero/reset remain valid");
    return 0;
}
