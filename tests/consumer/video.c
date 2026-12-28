/* Independent public-SDK oracle for the original compiled video guest. Bar geometry, colours, mailbox
 * addresses, the event code and the run window are hand-written literals here; nothing is read from the
 * guest or its fixture. The consumer runs the guest in the video profile until three frames have been
 * counted, checks the event code the handler stored for each frame, checks that the timer counter the
 * handler read moves downward from frame to frame, and compares every pixel of the 320 x 240 frame with
 * a model of the bar for frame count 3: tiles 0 and 1 are green, tiles 2 to 7 are red, and everything
 * outside the bar is zero. The frame bytes are also written to the path given as the third argument.
 *
 * After the pixels the consumer cross-checks the timer. On fresh instances it bisects the run budget at which the timer-started
 * marker word and each frame's timer slot are first written, subtracts the straight-line distances it was given to get the instant
 * of the TSTR store and of each TCNT0 load, and requires every stored counter to equal 0xFFFFFFFF less floor((load instant -
 * start instant) / divisor) exactly. It then requires each difference between successive load instants to lie inside the given
 * band of retired instructions per frame. The distances, the divisor and the band arrive as arguments:
 *   video-consumer IMAGE LENGTH FRAME_OUT TSTR_INDEX TSTR_TO_MARKER LOAD_TO_STORE DIVISOR BAND_LOW BAND_HIGH [MODE]
 * MODE is wrong-value (one expected pixel is altered) or unsupported-profile (the image runs under the scene profile).
 *
 * Exit codes of this consumer: 81 semantic_mismatch, 82 guest_failure, 83 missing_output, 84 band_mismatch,
 * 85 timer_mismatch. Each failure prints its reason as the first word of the first line of stderr. */
#include <dreamblast/dreamblast.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SEMANTIC_MISMATCH = 81, GUEST_FAILURE = 82, MISSING_OUTPUT = 83, BAND_MISMATCH = 84, TIMER_MISMATCH = 85 };
static const char *const reasons[] = {"semantic_mismatch", "guest_failure", "missing_output", "band_mismatch", "timer_mismatch"};

#define MAILBOX UINT32_C(0x8c030000)
#define MARKER_WORD 1U
#define SLOT_WORD 4U
#define MAILBOX_BYTES 144U
#define FRAMES 3U
#define CALL_LIMIT 12U
#define EVENT_CODE UINT32_C(0x320)
#define TIMER_RESET UINT32_C(0xffffffff)
#define BAR_Y 104U
#define BAR_X 32U
#define TILE_SIZE 32U
#define TILE_COUNT 8U
#define GREEN UINT16_C(0x07e0)
#define RED UINT16_C(0xf800)

#define FAIL(code, what) do { (void)fprintf(stderr, "%s: line %d %s\n", reasons[(code) - SEMANTIC_MISMATCH], __LINE__, (what)); return (code); } while (0)
#define REQUIRE(c) do { if (!(c)) FAIL(SEMANTIC_MISMATCH, #c); } while (0)
#define NEED(c) do { if (!(c)) FAIL(MISSING_OUTPUT, #c); } while (0)

static db_machine *owned;
static void cleanup(void) { db_destroy(owned); owned = NULL; }
static const char *stop_name(db_stop stop) {
    static const char *const names[] = {"DB_STOP_BUDGET", "DB_STOP_UNSUPPORTED_OPCODE", "DB_STOP_FETCH_FAULT", "DB_STOP_STORE_FAULT", "DB_STOP_LOAD_FAULT",
        "DB_STOP_ILLEGAL_SLOT", "DB_STOP_MAPLE_FAULT", "DB_STOP_AICA_FAULT", "DB_STOP_PROGRAM_RETURN", "DB_STOP_SERIAL_FULL", "DB_STOP_BIOS_VECTOR",
        "DB_STOP_BL1_EXCEPTION"};
    return (unsigned)stop < sizeof(names) / sizeof(names[0]) ? names[stop] : "DB_STOP_UNKNOWN";
}
static uint32_t word(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) | ((uint32_t)p[3] << 24U); }

/* The model of the bar for a frame count: tile t is green when bit t of the count is set, else red. */
static uint16_t model(unsigned x, unsigned y, uint32_t count) {
    if (y < BAR_Y || y >= BAR_Y + TILE_SIZE || x < BAR_X || x >= BAR_X + TILE_COUNT * TILE_SIZE) return 0U;
    return ((count >> ((x - BAR_X) / TILE_SIZE)) & 1U) != 0U ? GREEN : RED;
}

static int check_frame(db_machine *m, uint8_t *pixels, size_t capacity, int wrong) {
    db_framebuffer_snapshot info;
    REQUIRE(db_copy_framebuffer(m, pixels, capacity, &info) == DB_OK && info.valid == 1U && info.width == 320U && info.height == 240U &&
        info.stride_bytes == 640U && info.format == DB_PIXEL_FORMAT_RGB565_LE && info.length_bytes == capacity && info.vram_offset == 0U);
    for (unsigned y = 0U; y < 240U; ++y) {
        for (unsigned x = 0U; x < 320U; ++x) {
            const size_t offset = ((size_t)y * 320U + x) * 2U;
            uint16_t expect = model(x, y, FRAMES);
            if (wrong != 0 && x == BAR_X && y == BAR_Y) expect ^= 1U;
            REQUIRE(((uint16_t)pixels[offset] | ((uint16_t)pixels[offset + 1U] << 8U)) == expect);
        }
    }
    return 0;
}

/* Parameters of the timer cross-check, as given on the command line. */
typedef struct timing { uint64_t tstr_index, tstr_to_marker, load_to_store, divisor, band_low, band_high; } timing;

static const uint8_t *loaded_image;
static size_t loaded_length;

/* Runs a fresh instance for exactly the given number of retired instructions and reports whether the word at the address is non-zero.
 * Each call to the guest stays inside the public budget limit. */
static int word_set_after(uint64_t retired, uint32_t address, int *set) {
    db_machine *probe = NULL;
    uint8_t value[4];
    REQUIRE(db_create(DB_VIDEO_PROFILE_ID, &probe) == DB_OK);
    if (db_load(probe, loaded_image, loaded_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) { db_destroy(probe); FAIL(SEMANTIC_MISMATCH, "probe load"); }
    for (uint64_t left = retired; left != 0U;) {
        const uint32_t step = left > DB_MAX_BUDGET ? DB_MAX_BUDGET : (uint32_t)left;
        db_run_result r;
        if (db_run(probe, step, &r) != DB_OK || r.stop != DB_STOP_BUDGET || r.retired != step) { db_destroy(probe); FAIL(GUEST_FAILURE, "probe run"); }
        left -= step;
    }
    if (db_read_memory(probe, address, value, sizeof(value)) != DB_OK) { db_destroy(probe); FAIL(SEMANTIC_MISMATCH, "probe read"); }
    db_destroy(probe);
    *set = word(value) != 0U;
    return 0;
}

/* The smallest budget in (low, high] at which the word is non-zero; the word is zero at low and non-zero at high. */
static int first_budget(uint64_t low, uint64_t high, uint32_t address, uint64_t *found) {
    while (high - low > 1U) {
        const uint64_t middle = low + (high - low) / 2U;
        int set = 0;
        const int code = word_set_after(middle, address, &set);
        if (code != 0) return code;
        if (set != 0) high = middle; else low = middle;
    }
    *found = high;
    return 0;
}

/* Exact timer relation and the band. calls holds the mailbox after each completed one-million-instruction call. */
static int check_timing(uint8_t calls[][MAILBOX_BYTES], unsigned call_count, const timing *t, uint64_t *report_start, uint64_t loads[FRAMES], uint32_t counters[FRAMES], uint64_t differences[FRAMES - 1U]) {
    uint64_t marker_budget = 0U;
    unsigned first = 0U;
    while (first < call_count && word(calls[first] + 4U * MARKER_WORD) == 0U) ++first;
    if (first == call_count) FAIL(MISSING_OUTPUT, "the timer-started marker was never written");
    int code = first_budget((uint64_t)first * DB_MAX_BUDGET, (uint64_t)(first + 1U) * DB_MAX_BUDGET, MAILBOX + 4U * MARKER_WORD, &marker_budget);
    if (code != 0) return code;
    /* The marker store is retired number marker_budget (one based), so its index is one less, and the TSTR store lies before it. */
    const uint64_t tstr_index = marker_budget - 1U - t->tstr_to_marker;
    if (tstr_index != t->tstr_index) FAIL(TIMER_MISMATCH, "the observed TSTR store index differs from the admitted distance");
    const uint64_t anchor = tstr_index + 1U;
    *report_start = tstr_index;
    for (unsigned k = 0U; k < FRAMES; ++k) {
        const uint32_t address = MAILBOX + 4U * (SLOT_WORD + 2U * k);
        unsigned chunk = 0U;
        while (chunk < call_count && word(calls[chunk] + 4U * (SLOT_WORD + 2U * k)) == 0U) ++chunk;
        if (chunk == call_count) FAIL(MISSING_OUTPUT, "a timer slot was never written");
        uint64_t store_budget = 0U;
        code = first_budget((uint64_t)chunk * DB_MAX_BUDGET, (uint64_t)(chunk + 1U) * DB_MAX_BUDGET, address, &store_budget);
        if (code != 0) return code;
        loads[k] = store_budget - 1U - t->load_to_store; /* retired index of the TCNT0 load */
        const uint64_t reads = loads[k] - anchor;
        if (reads / t->divisor > UINT32_MAX) FAIL(TIMER_MISMATCH, "the elapsed count exceeds the counter");
        const uint32_t expected = TIMER_RESET - (uint32_t)(reads / t->divisor);
        if (counters[k] != expected) FAIL(TIMER_MISMATCH, "the stored counter differs from the divisor relation at its load instant");
    }
    for (unsigned k = 1U; k < FRAMES; ++k) {
        differences[k - 1U] = loads[k] - loads[k - 1U];
        if (differences[k - 1U] < t->band_low || differences[k - 1U] > t->band_high) FAIL(BAND_MISMATCH, "a per-frame retired difference lies outside the band");
    }
    return 0;
}

static int parse_number(const char *text, uint64_t *value) {
    char *end = NULL;
    if (text[0] < '0' || text[0] > '9') return 0;
    *value = strtoull(text, &end, 10);
    return end != NULL && *end == '\0';
}

int main(int argc, char **argv) {
    if (atexit(cleanup) != 0) return 74;
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) { (void)fprintf(stderr, "Dreamblast runtime identity mismatch\n"); return 73; }
    if (argc != 10 && argc != 11) return 64;
    int wrong = 0, scene = 0;
    if (argc == 11) {
        wrong = strcmp(argv[10], "wrong-value") == 0;
        scene = strcmp(argv[10], "unsupported-profile") == 0;
        if (!wrong && !scene) return 64;
    }
    timing t;
    if (!parse_number(argv[4], &t.tstr_index) || !parse_number(argv[5], &t.tstr_to_marker) || !parse_number(argv[6], &t.load_to_store) ||
        !parse_number(argv[7], &t.divisor) || !parse_number(argv[8], &t.band_low) || !parse_number(argv[9], &t.band_high) || t.divisor == 0U || t.band_low > t.band_high) return 64;
    char *end = NULL;
    const unsigned long length = strtoul(argv[2], &end, 10);
    if (argv[2][0] < '0' || argv[2][0] > '9' || end == NULL || *end != '\0' || length == 0UL || length > DB_SCENE_IMAGE_MAX || (length & 1UL)) return 64;
    static uint8_t image[DB_SCENE_IMAGE_MAX];
    FILE *f = fopen(argv[1], "rb");
    NEED(f != NULL);
    const size_t got = fread(image, 1U, sizeof(image), f);
    const int extra = fgetc(f), error = ferror(f), closed = fclose(f);
    NEED(!error && !closed && extra == EOF && got == length);
    loaded_image = image;
    loaded_length = got;
    REQUIRE(db_create(scene != 0 ? DB_SCENE_PROFILE_ID : DB_VIDEO_PROFILE_ID, &owned) == DB_OK);
    db_machine *m = owned;
    REQUIRE(db_load(m, image, got, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    static uint8_t calls[CALL_LIMIT][MAILBOX_BYTES];
    uint8_t *box = calls[0];
    uint32_t count = 0U;
    unsigned call_count = 0U;
    for (unsigned call = 0U; call < CALL_LIMIT && count < FRAMES; ++call) {
        db_run_result r;
        REQUIRE(db_run(m, DB_MAX_BUDGET, &r) == DB_OK);
        if (r.stop != DB_STOP_BUDGET) {
            (void)fprintf(stderr, "guest_failure: stop=%s pc=%08lx fault=%08lx opcode=%04x\n", stop_name(r.stop), (unsigned long)r.pc, (unsigned long)r.fault_address, (unsigned)r.opcode);
            return GUEST_FAILURE;
        }
        box = calls[call];
        REQUIRE(db_read_memory(m, MAILBOX, box, MAILBOX_BYTES) == DB_OK);
        count = word(box);
        call_count = call + 1U;
    }
    if (count < FRAMES) FAIL(MISSING_OUTPUT, "the frame count did not reach three within the window");
    REQUIRE(count == FRAMES);
    REQUIRE(word(box + 4U * MARKER_WORD) == 1U);
    uint32_t previous = TIMER_RESET, counters[FRAMES];
    for (unsigned i = 0U; i < FRAMES; ++i) {
        const uint32_t timer = word(box + 4U * (SLOT_WORD + 2U * i)), event = word(box + 4U * (SLOT_WORD + 2U * i + 1U));
        REQUIRE(event == EVENT_CODE);
        if (timer >= previous) FAIL(TIMER_MISMATCH, "the timer counter did not move downward between frames");
        previous = timer;
        counters[i] = timer;
    }
    static uint8_t pixels[DB_FRAME_BYTES];
    int code = check_frame(m, pixels, sizeof(pixels), wrong);
    if (code != 0) return code;
    uint64_t start = 0U, loads[FRAMES], differences[FRAMES - 1U];
    code = check_timing(calls, call_count, &t, &start, loads, counters, differences);
    if (code != 0) return code;
    FILE *out = fopen(argv[3], "wb");
    NEED(out != NULL);
    const size_t written = fwrite(pixels, 1U, sizeof(pixels), out);
    const int flushed = fclose(out);
    NEED(written == sizeof(pixels) && flushed == 0);
    cleanup();
    (void)printf("{\"schema\":1,\"status\":\"passed\",\"image_bytes\":%lu,\"core_identity\":\"%s\",\"observations\":[\"frame_count\",\"event_code\","
        "\"timer_marker\",\"pixels\",\"frame_written\",\"timer_exact\",\"band\"],\"frames\":%u,\"intevt\":%u,\"marker\":1,"
        "\"tstr_index\":%llu,\"load_indexes\":[%llu,%llu,%llu],\"counters\":[%lu,%lu,%lu],\"differences\":[%llu,%llu]}\n",
        length, EXPECTED_BUILD_ID, FRAMES, (unsigned)EVENT_CODE, (unsigned long long)start, (unsigned long long)loads[0], (unsigned long long)loads[1],
        (unsigned long long)loads[2], (unsigned long)counters[0], (unsigned long)counters[1], (unsigned long)counters[2],
        (unsigned long long)differences[0], (unsigned long long)differences[1]);
    return 0;
}
