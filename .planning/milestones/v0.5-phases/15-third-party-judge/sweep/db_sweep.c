/* Equivalence sweep. Compiled once against the pre-split Core sources and once against the current
 * ones (each with its own db_internal.h), it touches only fields both sides have. For both profiles
 * and every 16-bit word it runs one instruction under many register seeds, program counters, status
 * registers, delay-slot states and timer states, and prints one digest line per profile and word.
 * Every private field the digest covers is set before each case, so cases do not depend on each other.
 * Memory windows around the seed address and the program counter are saved and restored per case; a
 * digest of all memory is taken every 4096 words so stray writes outside the windows show. */
#include "db_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The pre-split header does not define the sound window; its values are the same on both sides. */
#ifndef DB_AICA_SOUND_BASE
#define DB_AICA_SOUND_BASE UINT32_C(0xa0800000)
#define DB_AICA_SOUND_SIZE UINT32_C(0x00200000)
#endif

static const uint32_t addrs[] = {
    /* diagnostic RAM edges */
    0x8c010000U, 0x8c010001U, 0x8c010002U, 0x8c010004U, 0x8c010040U, 0x8c0100fcU, 0x8c0100feU, 0x8c0100ffU,
    0x8c010100U, 0x8c010104U, 0x8c00fffcU, 0x8c00ffffU,
    /* scene RAM interior and edges */
    0x8c000000U, 0x8c000001U, 0x8c000002U, 0x8c000004U, 0x8c001000U, 0x8c001001U, 0x8c001002U, 0x8c001003U,
    0x8c7ffffcU, 0x8cfffff8U, 0x8cfffffcU, 0x8cfffffdU, 0x8cfffffeU, 0x8cffffffU, 0x8d000000U, 0x8d000001U,
    0x8d000004U, 0x8bfffffcU, 0x8bffffffU,
    /* video memory */
    0xa5000000U, 0xa5000001U, 0xa5000002U, 0xa5000004U, 0xa5400000U, 0xa57ffff8U, 0xa57ffffcU, 0xa57ffffdU,
    0xa57ffffeU, 0xa57fffffU, 0xa5800000U, 0xa5800004U, 0xa4fffffcU, 0xa4ffffffU,
    /* PVR registers and neighbours */
    0xa05f8000U, 0xa05f8040U, 0xa05f8044U, 0xa05f8045U, 0xa05f8048U, 0xa05f804cU, 0xa05f8050U, 0xa05f8054U,
    0xa05f805cU, 0xa05f8060U,
    /* Maple window and registers */
    0xa05f6bfcU, 0xa05f6bffU, 0xa05f6c00U, 0xa05f6c04U, 0xa05f6c05U, 0xa05f6c08U, 0xa05f6c10U, 0xa05f6c14U,
    0xa05f6c18U, 0xa05f6c1cU, 0xa05f6c1dU, 0xa05f6c1fU, 0xa05f6c20U,
    /* AICA registers */
    0xa06fffffU, 0xa0700000U, 0xa0700001U, 0xa0700004U, 0xa070003cU, 0xa0700040U, 0xa07027fcU, 0xa0702800U,
    0xa0702801U, 0xa0702804U,
    /* AICA sound window and its edges */
    0xa07fffffU, 0xa0800000U, 0xa0800001U, 0xa0800002U, 0xa0800004U, 0xa0900000U, 0xa09ffff8U, 0xa09ffffcU,
    0xa09ffffdU, 0xa09ffffeU, 0xa09fffffU, 0xa0a00000U, 0xa0a00001U, 0xa0a00004U,
    /* private P4 window and its neighbours */
    0xff00001cU, 0xff000020U, 0xff000021U, 0xff000024U, 0xff000028U, 0xff00002cU, 0xffd00000U, 0xffd00004U,
    0xffd00005U, 0xffd80000U, 0xffd80004U, 0xffd80005U, 0xffd80008U, 0xffd8000cU, 0xffd80010U, 0xffd80011U,
    0xffd80012U, 0xffd80014U,
    /* unmapped and unaligned */
    0x00000000U, 0x00000001U, 0x00000004U, 0x80000000U, 0x0c000000U, 0x0cfffffcU, 0xe0000000U, 0xfffffff0U,
    0xfffffffcU, 0xffffffffU
};
#define ADDR_COUNT (sizeof(addrs) / sizeof(addrs[0]))

static const struct { uint32_t sr; uint32_t t; } srs[4] = {
    {UINT32_C(0x400000f0), 0U}, {UINT32_C(0x600000f0), 1U}, {UINT32_C(0x000000f0), 0U}, {UINT32_C(0x50000000), 1U}
};

typedef struct window {
    uint8_t *bytes;
    size_t length;
    uint8_t saved[96];
} window;

typedef struct sweep {
    db_machine *machine;
    db_machine *reference;
    int scene;
    uint64_t cases;
} sweep;

static uint64_t mix(uint64_t hash, uint64_t value) {
    hash = (hash ^ value) * UINT64_C(0x9e3779b97f4a7c15);
    return hash ^ (hash >> 32U);
}

static uint64_t mix_bytes(uint64_t hash, const uint8_t *bytes, size_t length) {
    size_t i = 0U;
    for (; i + 8U <= length; i += 8U) {
        uint64_t value;
        memcpy(&value, bytes + i, 8U);
        hash = mix(hash, value);
    }
    for (; i < length; ++i) hash = mix(hash, bytes[i]);
    return hash;
}

static void fill(uint8_t *bytes, size_t length, uint64_t seed) {
    uint64_t x = seed;
    for (size_t i = 0U; i < length; ++i) {
        x ^= x << 13U; x ^= x >> 7U; x ^= x << 17U;
        bytes[i] = (uint8_t)(x >> 24U);
    }
}

static uint32_t reg_seed(unsigned i) {
    return (UINT32_C(0x13579bdf) * (i + 1U)) ^ UINT32_C(0x2468ace0);
}

/* The base device and register state, shared by every case. */
static void restore(db_machine *m, const db_machine *r) {
    m->state = r->state;
    m->sr = r->sr; m->ssr = r->ssr; m->spc = r->spc; m->sgr = r->sgr; m->vbr = r->vbr;
    m->expevt = r->expevt; m->intevt = r->intevt; m->tra = r->tra;
    memcpy(m->bank, r->bank, sizeof(m->bank));
    m->tmu_str0 = r->tmu_str0; m->tmu_tcor = r->tmu_tcor; m->tmu_tcnt = r->tmu_tcnt;
    m->tmu_tcr = r->tmu_tcr; m->tmu_ipra = r->tmu_ipra; m->tmu_armed = r->tmu_armed;
    m->tmu_anchor = r->tmu_anchor; m->tmu_event = r->tmu_event; m->tmu_wake = r->tmu_wake;
    m->pvr_fb_cfg_1 = r->pvr_fb_cfg_1; m->pvr_fb_cfg_2 = r->pvr_fb_cfg_2;
    m->pvr_fb_addr = r->pvr_fb_addr; m->pvr_fb_size = r->pvr_fb_size;
    m->maple_mdstar = r->maple_mdstar; m->maple_mdtsel = r->maple_mdtsel;
    m->maple_mden = r->maple_mden; m->maple_mdst = r->maple_mdst;
    for (unsigned i = 0U; i < 16U; ++i) m->aica_registers[i] = r->aica_registers[i];
    m->aica_registers[DB_AICA_COMMON_WORD / 4U] = r->aica_registers[DB_AICA_COMMON_WORD / 4U];
    m->input = r->input;
    m->audio_sample_position = r->audio_sample_position;
    m->voice_active = r->voice_active; m->voice_started = r->voice_started; m->voice_loop = r->voice_loop;
    m->voice_lsa = r->voice_lsa; m->voice_lea = r->voice_lea; m->voice_start_address = r->voice_start_address;
    m->voice_cursor = r->voice_cursor;
    m->source_revision = r->source_revision;
    m->image_length = r->image_length; m->image_address = r->image_address; m->image_entry = r->image_entry;
    m->bus = NULL;
}

static int add_window(const sweep *s, uint32_t address, window *w, unsigned *count) {
    const db_machine *m = s->machine;
    const struct { uint8_t *bytes; uint32_t base; uint32_t size; } regions[3] = {
        {s->scene ? m->scene_ram : (uint8_t *)m->diagnostic_ram, s->scene ? DB_SCENE_RAM_BASE : DB_RAM_BASE,
         s->scene ? DB_SCENE_RAM_SIZE : DB_RAM_SIZE},
        {s->scene ? m->scene_vram : NULL, DB_SCENE_VRAM_BASE, DB_SCENE_VRAM_SIZE},
        {s->scene ? m->scene_sound_ram : NULL, DB_AICA_SOUND_BASE, DB_AICA_SOUND_SIZE}
    };
    const int64_t low = (int64_t)address - 16, high = (int64_t)address + 80;
    for (unsigned i = 0U; i < 3U; ++i) {
        if (regions[i].bytes == NULL) continue;
        const int64_t base = regions[i].base, end = base + (int64_t)regions[i].size;
        const int64_t l = low > base ? low : base, h = high < end ? high : end;
        if (l >= h) continue;
        w[*count].bytes = regions[i].bytes + (l - base);
        w[*count].length = (size_t)(h - l);
        memcpy(w[*count].saved, w[*count].bytes, w[*count].length);
        ++*count;
    }
    return 1;
}

static uint64_t digest_state(const db_machine *m, db_status status, const db_run_result *r, const window *w, unsigned count) {
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    h = mix(h, (uint64_t)status); h = mix(h, (uint64_t)r->stop); h = mix(h, r->requested);
    h = mix(h, r->retired); h = mix(h, r->cumulative_retired); h = mix(h, r->pc);
    h = mix(h, r->fault_address); h = mix(h, r->opcode);
    for (unsigned i = 0U; i < 16U; ++i) h = mix(h, m->state.gpr[i]);
    h = mix(h, m->state.pc); h = mix(h, m->state.loaded); h = mix(h, m->state.retired);
    h = mix(h, m->state.pending_branch); h = mix(h, m->state.branch_target); h = mix(h, m->state.t);
    h = mix(h, m->sr); h = mix(h, m->ssr); h = mix(h, m->spc); h = mix(h, m->sgr); h = mix(h, m->vbr);
    h = mix(h, m->expevt); h = mix(h, m->intevt); h = mix(h, m->tra);
    for (unsigned i = 0U; i < 8U; ++i) h = mix(h, m->bank[i]);
    h = mix(h, m->tmu_str0); h = mix(h, m->tmu_tcor); h = mix(h, m->tmu_tcnt); h = mix(h, m->tmu_tcr);
    h = mix(h, m->tmu_ipra); h = mix(h, m->tmu_armed); h = mix(h, m->tmu_anchor); h = mix(h, m->tmu_event);
    h = mix(h, m->tmu_wake);
    h = mix(h, m->pvr_fb_cfg_1); h = mix(h, m->pvr_fb_cfg_2); h = mix(h, m->pvr_fb_addr); h = mix(h, m->pvr_fb_size);
    h = mix(h, m->maple_mdstar); h = mix(h, m->maple_mdtsel); h = mix(h, m->maple_mden); h = mix(h, m->maple_mdst);
    for (unsigned i = 0U; i < 16U; ++i) h = mix(h, m->aica_registers[i]);
    h = mix(h, m->aica_registers[DB_AICA_COMMON_WORD / 4U]);
    h = mix(h, m->audio_sample_position); h = mix(h, m->voice_active); h = mix(h, m->voice_started);
    h = mix(h, m->voice_loop); h = mix(h, m->voice_lsa); h = mix(h, m->voice_lea);
    h = mix(h, m->voice_start_address); h = mix(h, m->voice_cursor); h = mix(h, m->source_revision);
    h = mix(h, m->input.pressed_buttons); h = mix(h, m->image_length);
    for (unsigned i = 0U; i < count; ++i) h = mix_bytes(h, w[i].bytes, w[i].length);
    return h;
}

static uint64_t digest_all_memory(const sweep *s) {
    const db_machine *m = s->machine;
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    h = mix_bytes(h, m->diagnostic_ram, sizeof(m->diagnostic_ram));
    if (s->scene) {
        h = mix_bytes(h, m->scene_ram, DB_SCENE_RAM_SIZE);
        h = mix_bytes(h, m->scene_vram, DB_SCENE_VRAM_SIZE);
        h = mix_bytes(h, m->scene_sound_ram, DB_AICA_SOUND_SIZE);
    }
    h = mix_bytes(h, (const uint8_t *)m->aica_registers, sizeof(m->aica_registers));
    return h;
}

/* One case. mode 0: Rn and Rm both hold the seed address; mode 1: only Rn; mode 2: only Rm. */
static uint64_t run_case(sweep *s, uint16_t word, uint32_t pc, uint32_t address, unsigned mode, unsigned sr_index,
                         int slot, int timer, uint32_t budget) {
    db_machine *m = s->machine;
    restore(m, s->reference);
    m->sr = srs[sr_index].sr;
    m->state.t = srs[sr_index].t;
    m->state.loaded = 1U;
    m->state.retired = 12345U;
    for (unsigned i = 0U; i < 16U; ++i) m->state.gpr[i] = reg_seed(i);
    const unsigned n = (word >> 8U) & 15U, source = (word >> 4U) & 15U;
    if (mode != 2U) m->state.gpr[n] = address;
    if (mode != 1U) m->state.gpr[source] = address;
    m->state.pc = pc;
    if (slot) {
        m->state.pending_branch = 1U;
        m->state.branch_target = s->scene ? UINT32_C(0x8c002000) : UINT32_C(0x8c010080);
    }
    if (timer) {
        m->tmu_str0 = 1U; m->tmu_tcor = 3U; m->tmu_tcnt = 2U; m->tmu_tcr = 0x0020U; m->tmu_ipra = 0x8000U;
        m->tmu_armed = 1U; m->tmu_anchor = 12345U; m->tmu_event = 12345U; m->tmu_wake = 12345U;
    }
    window w[6];
    unsigned count = 0U;
    add_window(s, address, w, &count);
    add_window(s, pc, w, &count);
    const uint32_t base = s->scene ? DB_SCENE_RAM_BASE : DB_RAM_BASE;
    const uint32_t size = s->scene ? DB_SCENE_RAM_SIZE : DB_RAM_SIZE;
    uint8_t *ram = s->scene ? m->scene_ram : m->diagnostic_ram;
    const uint8_t low = (uint8_t)(word & 0xffU), high = (uint8_t)(word >> 8U);
    const int pc_in_ram = pc >= base && (uint64_t)pc - base + 2U <= size;
    if (pc_in_ram) { ram[pc - base] = low; ram[pc - base + 1U] = high; }
    db_run_result result;
    memset(&result, 0, sizeof(result));
    const db_status status = db_run(m, budget, &result);
    const uint64_t h = digest_state(m, status, &result, w, count);
    for (unsigned i = count; i > 0U; --i) memcpy(w[i - 1U].bytes, w[i - 1U].saved, w[i - 1U].length);
    ++s->cases;
    return h;
}

int main(void) {
    sweep sweeps[2];
    const char *ids[2] = {DB_PROFILE_ID, DB_SCENE_PROFILE_ID};
    for (int p = 0; p < 2; ++p) {
        sweeps[p].scene = p;
        sweeps[p].cases = 0U;
        if (db_create(ids[p], &sweeps[p].machine) != DB_OK || db_create(ids[p], &sweeps[p].reference) != DB_OK) return 2;
        db_machine *m = sweeps[p].machine;
        fill(m->diagnostic_ram, sizeof(m->diagnostic_ram), 11U);
        if (p) {
            fill(m->scene_ram, DB_SCENE_RAM_SIZE, 22U);
            fill(m->scene_vram, DB_SCENE_VRAM_SIZE, 33U);
            fill(m->scene_sound_ram, DB_AICA_SOUND_SIZE, 44U);
        }
        db_machine *r = sweeps[p].reference;
        r->pvr_fb_cfg_1 = 0x11111111U; r->pvr_fb_cfg_2 = 0x22222222U; r->pvr_fb_addr = 0x33333333U; r->pvr_fb_size = 0x44444444U;
        r->maple_mdstar = 0x55555555U; r->maple_mdtsel = 0x66666666U; r->maple_mden = 0x77777777U; r->maple_mdst = 0x88888888U;
        for (unsigned i = 0U; i < 16U; ++i) r->aica_registers[i] = 0xa1a10000U + i;
        r->aica_registers[DB_AICA_COMMON_WORD / 4U] = 0xc0c0c0c0U;
        for (unsigned i = 0U; i < 8U; ++i) r->bank[i] = 0xb0b00000U + i * 0x111U;
        r->ssr = 0x40000010U; r->spc = 0x8c003000U; r->sgr = 0x8c004000U; r->vbr = 0x8c005000U;
        r->tra = 0x54U; r->expevt = 0x160U; r->intevt = 0x400U;
        r->voice_lsa = 7U; r->voice_lea = 9U; r->voice_cursor = 3U; r->source_revision = 5U;
    }
    uint64_t total = 0U;
    for (uint32_t word = 0U; word <= 0xffffU; ++word) {
        for (int p = 0; p < 2; ++p) {
            sweep *s = &sweeps[p];
            const uint32_t normal_pc = p ? UINT32_C(0x8c001000) : UINT32_C(0x8c010040);
            const uint32_t ram_end = (p ? DB_SCENE_RAM_BASE : DB_RAM_BASE) + (p ? DB_SCENE_RAM_SIZE : DB_RAM_SIZE);
            const uint32_t special[5] = {ram_end - 2U, ram_end, (p ? DB_SCENE_RAM_BASE : DB_RAM_BASE) + 1U,
                                         (p ? DB_SCENE_RAM_BASE : DB_RAM_BASE) - 2U, UINT32_C(0xfffffffe)};
            uint64_t main_digest = 0U;
            for (size_t a = 0U; a < ADDR_COUNT; ++a)
                for (int slot = 0; slot < 2; ++slot) {
                    for (unsigned mode = 0U; mode < 3U; ++mode)
                        for (unsigned sr = 0U; sr < 4U; ++sr)
                            main_digest = mix(main_digest, run_case(s, (uint16_t)word, normal_pc, addrs[a], mode, sr, slot, 0, 1U));
                    for (unsigned k = 0U; k < 5U; ++k)
                        main_digest = mix(main_digest, run_case(s, (uint16_t)word, special[k], addrs[a], 0U, 0U, slot, 0, 1U));
                    if (a < 3U)
                        for (unsigned sr = 0U; sr < 4U; ++sr)
                            main_digest = mix(main_digest, run_case(s, (uint16_t)word, normal_pc, addrs[a], 0U, sr, slot, 1, 1U));
                }
            const uint64_t zero_digest = run_case(s, (uint16_t)word, normal_pc, UINT32_C(0x8c001000), 0U, 0U, 0, 0, 0U);
            printf("%d %04x %016" PRIx64 " %016" PRIx64 "\n", p, (unsigned)word, main_digest, zero_digest);
            if ((word & 4095U) == 0U) printf("F %d %04x %016" PRIx64 "\n", p, (unsigned)word, digest_all_memory(s));
            total = s->cases;
        }
    }
    (void)total;
    printf("CASES %" PRIu64 " %" PRIu64 "\n", sweeps[0].cases, sweeps[1].cases);
    for (int p = 0; p < 2; ++p) { db_destroy(sweeps[p].machine); db_destroy(sweeps[p].reference); }
    return 0;
}
