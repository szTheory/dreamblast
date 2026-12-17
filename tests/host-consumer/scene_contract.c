#define _POSIX_C_SOURCE 200809L
#include <dreamblast/dreamblast.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <inttypes.h>
#include <sys/stat.h>
#include <unistd.h>

_Static_assert(DB_API_REVISION == 10U, "The independent host consumer requires API revision 10");

enum { GUEST_BYTES = 484, FRAME_BYTES = 153600, AUDIO_FRAMES = 204 };

#ifdef DB_CONTRACT_WRONG_EXPECTED_PIXEL
#define NEUTRAL_EXPECTED_COLOR UINT16_C(0x07e1)
#else
#define NEUTRAL_EXPECTED_COLOR UINT16_C(0x07e0)
#endif

#ifdef DB_CONTRACT_WRONG_EXPECTED_PCM
#define EXPECTED_PCM_AMPLITUDE INT16_C(2049)
#else
#define EXPECTED_PCM_AMPLITUDE INT16_C(2048)
#endif

static int fail(const char *name)
{
    (void)fprintf(stderr, "SCENE_CONTRACT: %s\n", name);
    return 1;
}

static int read_guest(const char *path, uint8_t image[GUEST_BYTES])
{
    int descriptor = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (descriptor < 0) return 0;
    struct stat info;
    if (fstat(descriptor, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size != GUEST_BYTES) {
        (void)close(descriptor);
        return 0;
    }
    FILE *file = fdopen(descriptor, "rb");
    if (file == NULL) (void)close(descriptor);
    if (file == NULL) return 0;
    size_t read_count = fread(image, 1U, GUEST_BYTES, file);
    int extra = fgetc(file);
    int failed = ferror(file);
    int closed = fclose(file);
    return read_count == GUEST_BYTES && extra == EOF && failed == 0 && closed == 0;
}

static int check_frame(const uint8_t frame[FRAME_BYTES], uint16_t color)
{
    for (uint32_t y = 0U; y < DB_FRAME_HEIGHT; ++y) {
        for (uint32_t x = 0U; x < DB_FRAME_WIDTH; ++x) {
            uint16_t expected = x >= 64U && x < 80U && y >= 64U && y < 80U ? color : 0U;
            size_t offset = (size_t)y * DB_FRAME_STRIDE_BYTES + (size_t)x * 2U;
            uint16_t actual = (uint16_t)frame[offset] | ((uint16_t)frame[offset + 1U] << 8U);
            if (actual != expected) return 0;
        }
    }
    return 1;
}

static int check_pcm(const uint8_t pcm[AUDIO_FRAMES * 4U])
{
    for (uint32_t frame = 0U; frame < AUDIO_FRAMES; ++frame) {
        uint64_t sample_index = UINT64_C(4) + frame;
        int16_t expected = sample_index % UINT64_C(100) < UINT64_C(50) ?
            EXPECTED_PCM_AMPLITUDE : (int16_t)-EXPECTED_PCM_AMPLITUDE;
        uint16_t bits = (uint16_t)expected;
        uint8_t low = (uint8_t)bits;
        uint8_t high = (uint8_t)(bits >> 8U);
        size_t offset = (size_t)frame * 4U;
        if (pcm[offset] != low || pcm[offset + 1U] != high ||
            pcm[offset + 2U] != low || pcm[offset + 3U] != high) return 0;
    }
    return 1;
}

static int write_fresh_file(const char *directory, const char *name, const void *bytes, size_t length)
{
    char path[4096];
    int count = snprintf(path, sizeof(path), "%s/%s", directory, name);
    if (count < 0 || (size_t)count >= sizeof(path)) return 0;
    int descriptor = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (descriptor < 0) return 0;
    struct stat info;
    int ok = fstat(descriptor, &info) == 0 && S_ISREG(info.st_mode);
    const uint8_t *cursor = bytes;
    size_t remaining = length;
    while (ok && remaining > 0U) {
        ssize_t written = write(descriptor, cursor, remaining);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) { ok = 0; break; }
        cursor += (size_t)written;
        remaining -= (size_t)written;
    }
    if (ok && fsync(descriptor) != 0) ok = 0;
    if (close(descriptor) != 0) ok = 0;
    return ok;
}

static int write_replay_outputs(const char *directory, const uint8_t neutral[FRAME_BYTES],
    const uint8_t pressed[FRAME_BYTES], const uint8_t silence[16], const uint8_t pcm[AUDIO_FRAMES * 4U])
{
    struct stat info;
    if (lstat(directory, &info) != 0 || !S_ISDIR(info.st_mode)) return 0;
    if (!write_fresh_file(directory, "neutral.rgb565le", neutral, FRAME_BYTES) ||
        !write_fresh_file(directory, "pressed.rgb565le", pressed, FRAME_BYTES) ||
        !write_fresh_file(directory, "silent.pcm16le", silence, 16U) ||
        !write_fresh_file(directory, "pressed.pcm16le", pcm, AUDIO_FRAMES * 4U)) return 0;
    char metadata[2048];
    int length = snprintf(metadata, sizeof(metadata),
        "{\"schema\":1,\"api_revision\":10,\"profile\":\"dreamcast-direct-load-scene\","
        "\"consumer_pid\":%ld,\"runs\":[{\"requested_retired\":1597,\"completed_retired\":1597,\"cumulative_retired\":1597},"
        "{\"requested_retired\":1101,\"completed_retired\":1101,\"cumulative_retired\":2698}],"
        "\"snapshots\":[{\"name\":\"neutral\",\"width\":320,\"height\":240,\"stride_bytes\":640,\"format\":\"rgb565le\",\"bytes\":153600,\"retired\":1597},"
        "{\"name\":\"pressed\",\"width\":320,\"height\":240,\"stride_bytes\":640,\"format\":\"rgb565le\",\"bytes\":153600,\"retired\":2698}],"
        "\"audio\":[{\"name\":\"silent\",\"frames\":4,\"bytes\":16,\"start_sample\":0,\"end_sample\":4,\"format\":\"pcm16le-stereo\"},"
        "{\"name\":\"pressed\",\"frames\":204,\"bytes\":816,\"start_sample\":4,\"end_sample\":208,\"format\":\"pcm16le-stereo\"}]}\n",
        (long)getpid());
    return length > 0 && (size_t)length < sizeof(metadata) &&
        write_fresh_file(directory, "replay.json", metadata, (size_t)length);
}

int main(int argc, char **argv)
{
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        (void)fprintf(stderr, "Dreamblast runtime identity mismatch\n");
        return 73;
    }
    if (argc != 2 && argc != 3) return fail("fixture argument missing");
    uint8_t guest[GUEST_BYTES];
    if (!read_guest(argv[1], guest)) return fail("fixture length is not exact");
    db_profile profile;
    if (db_get_profile(DB_SCENE_PROFILE_ID, &profile) != DB_OK ||
        profile.id == NULL || strcmp(profile.id, DB_SCENE_PROFILE_ID) != 0 ||
        profile.vram_base != DB_SCENE_VRAM_BASE || profile.vram_size != DB_SCENE_VRAM_SIZE ||
        profile.image_max != DB_SCENE_IMAGE_MAX || profile.entry != DB_SCENE_ENTRY ||
        profile.max_budget != DB_MAX_BUDGET) return fail("scene profile metadata differs");
    db_machine *machine = NULL;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL)
        return fail("scene machine creation failed");
    if (db_load(machine, guest, sizeof(guest), DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) {
        db_destroy(machine);
        return fail("scene guest load failed");
    }
    memset(guest, 0, sizeof(guest));
    db_scene_input input = {0U, 0U, 0U, 128U, 128U};
    if (db_submit_input(machine, &input) != DB_OK) {
        db_destroy(machine);
        return fail("neutral input submit failed");
    }
    input.pressed_buttons = DB_SCENE_BUTTON_A;
    db_run_result neutral_run;
    memset(&neutral_run, 0, sizeof(neutral_run));
    if (db_run(machine, 1597U, &neutral_run) != DB_OK || neutral_run.stop != DB_STOP_BUDGET ||
        neutral_run.retired != 1597U || neutral_run.cumulative_retired != 1597U) {
        db_destroy(machine);
        return fail("neutral workpoint differs");
    }
    uint8_t neutral[FRAME_BYTES];
    uint8_t pressed[FRAME_BYTES];
    db_framebuffer_snapshot frame;
    memset(neutral, 0xa5, sizeof(neutral));
    if (db_copy_framebuffer(machine, neutral, sizeof(neutral), &frame) != DB_OK || frame.valid != 1U ||
        frame.width != DB_FRAME_WIDTH || frame.height != DB_FRAME_HEIGHT ||
        frame.stride_bytes != DB_FRAME_STRIDE_BYTES || frame.format != DB_PIXEL_FORMAT_RGB565_LE ||
        frame.length_bytes != FRAME_BYTES || frame.vram_offset != 0U || frame.source_revision != 260U ||
        frame.retired != 1597U || !check_frame(neutral, NEUTRAL_EXPECTED_COLOR)) {
        db_destroy(machine);
        return fail("neutral framebuffer differs");
    }
    uint8_t silence[16];
    memset(silence, 0xa5, sizeof(silence));
    db_audio_snapshot audio;
    if (db_advance_audio(machine, 4U, silence, sizeof(silence), &audio) != DB_OK ||
        audio.format != DB_AUDIO_FORMAT_PCM16_LE || audio.sample_rate != DB_AUDIO_SAMPLE_RATE ||
        audio.channels != DB_AUDIO_CHANNELS || audio.frames != 4U || audio.bytes != sizeof(silence) ||
        audio.start_sample != 0U || audio.end_sample != 4U ||
        memcmp(silence, (uint8_t[16]){0U}, sizeof(silence)) != 0) {
        db_destroy(machine);
        return fail("initial silent PCM differs");
    }
    if (db_submit_input(machine, &input) != DB_OK) {
        db_destroy(machine);
        return fail("pressed input submit failed");
    }
    input.pressed_buttons = 0U;
    db_run_result pressed_run;
    memset(&pressed_run, 0, sizeof(pressed_run));
    if (db_run(machine, 1101U, &pressed_run) != DB_OK || pressed_run.stop != DB_STOP_BUDGET ||
        pressed_run.retired != 1101U || pressed_run.cumulative_retired != 2698U) {
        db_destroy(machine);
        return fail("pressed workpoint differs");
    }
    memset(pressed, 0xa5, sizeof(pressed));
    if (db_copy_framebuffer(machine, pressed, sizeof(pressed), &frame) != DB_OK || frame.valid != 1U ||
        frame.source_revision != 516U || frame.retired != 2698U ||
        !check_frame(pressed, UINT16_C(0xf800)) || !check_frame(neutral, UINT16_C(0x07e0))) {
        db_destroy(machine);
        return fail("pressed framebuffer or copied snapshot differs");
    }
    uint8_t pcm[AUDIO_FRAMES * 4U];
    memset(pcm, 0xa5, sizeof(pcm));
    if (db_advance_audio(machine, AUDIO_FRAMES, pcm, sizeof(pcm), &audio) != DB_OK ||
        audio.format != DB_AUDIO_FORMAT_PCM16_LE || audio.sample_rate != DB_AUDIO_SAMPLE_RATE ||
        audio.channels != DB_AUDIO_CHANNELS || audio.frames != AUDIO_FRAMES || audio.bytes != sizeof(pcm) ||
        audio.start_sample != 4U || audio.end_sample != 208U || !check_pcm(pcm)) {
        db_destroy(machine);
        return fail("pressed PCM sample bytes or range differs");
    }
    if (db_reset(machine) != DB_OK || db_copy_framebuffer(machine, pressed, sizeof(pressed), &frame) != DB_NO_OUTPUT ||
        db_advance_audio(machine, 0U, NULL, 0U, &audio) != DB_OK ||
        audio.frames != 0U || audio.bytes != 0U || audio.start_sample != 0U || audio.end_sample != 0U) {
        db_destroy(machine);
        return fail("reset no-output or audio-origin postcondition differs");
    }
    db_snapshot state;
    memset(&state, 0, sizeof(state));
    if (db_inspect(machine, &state) != DB_OK || state.loaded != 1U || state.retired != 0U ||
        state.pc != DB_SCENE_ENTRY) {
        db_destroy(machine);
        return fail("reset machine state differs");
    }
    db_destroy(machine);
    if (argc == 3 && !write_replay_outputs(argv[2], neutral, pressed, silence, pcm))
        return fail("fresh replay output write failed");
    (void)printf("PASS: independent scene consumer; revision=%u neutral=1597 pressed=2698 pcm=4..207 reset=no-output\n",
                 (unsigned)DB_API_REVISION);
    return 0;
}
