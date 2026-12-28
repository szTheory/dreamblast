/* Same-source private boundary probe: no public state setter or test ABI. It includes the Core
 * source and reads hidden fields directly, so it is an implementation-aware regression and
 * atomicity check of this Core, not an oracle (the literal oracle is tests/test_timer_state.c).
 * Groups are selected with --group NAME; with no argument every group runs in order and the final
 * line carries the counted results.
 *   hidden:     every timer, system and bank field after run(k) + run(n - k) equals run(n) for every k in
 *               windows around the TSTR store, each entry and each RTE of a three-entry guest, and the structural
 *               timer invariants hold after every single step of that guest.
 *   stopped:    the same invariants after every single step of a guest that leaves a request asserted and masked
 *               across a TSTR stop, changes TPSC and writes TCNT0 = 0 with STR0 clear, and lets UNF set while UNIE
 *               is clear, then a whole run equals the stepped run.
 *   atomic:     a refused TCR0 or TSTR write and every kept LOAD_FAULT or STORE_FAULT leave the whole
 *               machine struct and the scene memory unchanged, twice, with the timer idle and in flight.
 *   saturation: timer arithmetic near UINT64_MAX and with TCOR0 0xFFFFFFFF at /64 never wraps.
 *   init:       db_reset and db_load restore every timer, system and bank field.
 *   observer: the host observer db_read_memory refuses every private P4 system address at
 *             every length in both profiles and leaves the caller buffer untouched, and the
 *             private resolver still classifies the system registers as DB_MEMORY_SYSTEM when
 *             a guest-side access asks for them. */
#include "../src/dreamblast.c"
#include <stdio.h>
#include "../src/db_cpu.c"
#include "../src/db_fpu.c"
#include "../src/db_holly.c"
#include "../src/db_gd_sys.c"
#include "../src/db_gd_g1.c"
#include "../src/db_boot.c"
static const char *current_group = "none";

#define CHECK(c) do { \
    if (!(c)) { \
        (void)fprintf(stderr, "FAIL group=%s %s:%d: %s\n", current_group, __FILE__, __LINE__, #c); \
        return 1; \
    } \
} while (0)

#define ENTRY UINT32_C(0x8C010000)

static int load_words(db_machine *machine, const uint16_t *words, size_t count) {
    uint8_t bytes[512];
    if (count * 2U > sizeof(bytes)) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0xFF));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, count * 2U, ENTRY, ENTRY) == DB_OK;
}

/* The eight private P4 system addresses (SH7750 Table 5.1 TRA, EXPEVT, INTEVT; Table 12.2 TSTR,
 * TCOR0, TCNT0, TCR0; Table 19.2 IPRA), written as plain literals rather than Core macros. */
static const uint32_t p4_addresses[] = {
    UINT32_C(0xFF000020), UINT32_C(0xFF000024), UINT32_C(0xFF000028), UINT32_C(0xFFD80004),
    UINT32_C(0xFFD80008), UINT32_C(0xFFD8000C), UINT32_C(0xFFD80010), UINT32_C(0xFFD00004)
};
static const size_t p4_lengths[] = {1U, 2U, 4U};
static const char *const profile_ids[] = {DB_PROFILE_ID, DB_SCENE_PROFILE_ID};

static unsigned hidden_splits;
static unsigned atomic_checks;
static unsigned observer_refused;

static int group_observer(void) {
    static const uint16_t nop_words[] = {UINT16_C(0x0009), UINT16_C(0x0009)};
    unsigned refused = 0U;
    for (size_t p = 0U; p < sizeof(profile_ids) / sizeof(profile_ids[0]); ++p) {
        db_machine *machine = NULL;
        CHECK(db_create(profile_ids[p], &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, nop_words, 2U));
        for (size_t a = 0U; a < sizeof(p4_addresses) / sizeof(p4_addresses[0]); ++a) {
            for (size_t l = 0U; l < sizeof(p4_lengths) / sizeof(p4_lengths[0]); ++l) {
                uint8_t canary[4];
                memset(canary, 0xA5, sizeof(canary));
                const db_status status = db_read_memory(machine, p4_addresses[a], canary, p4_lengths[l]);
                int intact = 1;
                for (size_t i = 0U; i < sizeof(canary); ++i)
                    if (canary[i] != UINT8_C(0xA5)) intact = 0;
                CHECK(status == DB_INVALID_ARGUMENT);
                CHECK(intact == 1);
                ++refused;
            }
        }
        db_destroy(machine);
    }
    CHECK(refused == 48U);
    observer_refused = refused;

    /* Same-source part: the kind that the explicit refusal guards is reachable by a guest-side
     * access (allow_system 1, width and length 4) in the scene profile and only there. */
    db_machine *scene = NULL;
    db_machine *diagnostic = NULL;
    int index = -1;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &scene) == DB_OK && db_create(DB_PROFILE_ID, &diagnostic) == DB_OK);
    for (size_t a = 0U; a < 3U; ++a) {
        CHECK(resolve_memory(scene, p4_addresses[a], 4U, 4U, 1, 1, &index) == DB_MEMORY_SYSTEM);
        CHECK(index == (int)a);
        CHECK(resolve_memory(scene, p4_addresses[a], 4U, 4U, 1, 0, &index) == DB_MEMORY_INVALID);
        CHECK(resolve_memory(diagnostic, p4_addresses[a], 4U, 4U, 1, 1, &index) == DB_MEMORY_INVALID);
    }
    db_destroy(scene);
    db_destroy(diagnostic);
    (void)printf("OBSERVER refused=%u canary=intact\n", refused);
    return 0;
}


/* Probe guest: the drive guest of the suite with TCOR0 5, TCNT0 2, /4, IPRA level 8, IMASK 7 and 80 wait iterations
 * (three entries 96 retired instructions apart). Same words as the suite's drive guest patched for that row. */
static const uint16_t probe_timer_period_words[] = {
    UINT16_C(0xD818), /* core:mov-l-pcrel | mov.l .+100,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD918), /* core:mov-l-pcrel | mov.l .+100,r9 */
    UINT16_C(0xDA19), /* core:mov-l-pcrel | mov.l .+102,r10 */
    UINT16_C(0xDB19), /* core:mov-l-pcrel | mov.l .+104,r11 */
    UINT16_C(0xDC1A), /* core:mov-l-pcrel | mov.l .+106,r12 */
    UINT16_C(0xDD1A), /* core:mov-l-pcrel | mov.l .+108,r13 */
    UINT16_C(0xDE1B), /* core:mov-l-pcrel | mov.l .+110,r14 */
    UINT16_C(0xD81B), /* core:mov-l-pcrel | mov.l .+112,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xD21B), /* core:mov-l-pcrel | mov.l .+112,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xD21B), /* core:mov-l-pcrel | mov.l .+112,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xD81B), /* core:mov-l-pcrel | mov.l .+112,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD41B), /* core:mov-l-pcrel | mov.l .+112,r4 */
    UINT16_C(0x440E), /* ldc-sr | ldc r4,sr */
    UINT16_C(0xD61B), /* core:mov-l-pcrel | mov.l .+112,r6 */
    UINT16_C(0xD31C), /* core:mov-l-pcrel | mov.l .+114,r3 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8FFD), /* core:bf-s | bf/s .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xD81A), /* core:mov-l-pcrel | mov.l .+108,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xD81A), /* core:mov-l-pcrel | mov.l .+108,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD41A), /* core:mov-l-pcrel | mov.l .+108,r4 */
    UINT16_C(0x440E), /* ldc-sr | ldc r4,sr */
    UINT16_C(0xD31A), /* core:mov-l-pcrel | mov.l .+108,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8FFD), /* core:bf-s | bf/s .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x0002), /* stc-sr | stc sr,r0 */
    UINT16_C(0x1909), /* core:mov-l-disp-store | mov.l r0,@(36,r9) */
    UINT16_C(0x65A1), /* core:mov-w-load | mov.w @r10,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195A), /* core:mov-l-disp-store | mov.l r5,@(40,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195B), /* core:mov-l-disp-store | mov.l r5,@(44,r9) */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x195C), /* core:mov-l-disp-store | mov.l r5,@(48,r9) */
    UINT16_C(0xD013), /* core:mov-l-pcrel | mov.l .+80,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFB00), /* data:P_VBR-lo | .word 0xFB00 */
    UINT16_C(0x8C00), /* data:P_VBR-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x8000), /* data:P_IPRA1-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA1-hi | .word 0x0000 */
    UINT16_C(0x0005), /* data:P_TCOR-lo | .word 0x0005 */
    UINT16_C(0x0000), /* data:P_TCOR-hi | .word 0x0000 */
    UINT16_C(0x0002), /* data:P_TCNT-lo | .word 0x0002 */
    UINT16_C(0x0000), /* data:P_TCNT-hi | .word 0x0000 */
    UINT16_C(0x0020), /* data:P_TCR1-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:P_TCR1-hi | .word 0x0000 */
    UINT16_C(0x0070), /* data:P_SR1-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:P_SR1-hi | .word 0x4000 */
    UINT16_C(0x0001), /* data:P_TSTR1-lo | .word 0x0001 */
    UINT16_C(0x0000), /* data:P_TSTR1-hi | .word 0x0000 */
    UINT16_C(0x0050), /* data:P_WAIT1-lo | .word 0x0050 */
    UINT16_C(0x0000), /* data:P_WAIT1-hi | .word 0x0000 */
    UINT16_C(0x8000), /* data:P_IPRA2-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA2-hi | .word 0x0000 */
    UINT16_C(0x0120), /* data:P_TCR2-lo | .word 0x0120 */
    UINT16_C(0x0000), /* data:P_TCR2-hi | .word 0x0000 */
    UINT16_C(0x0070), /* data:P_SR2-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:P_SR2-hi | .word 0x4000 */
    UINT16_C(0x0001), /* data:P_WAIT2-lo | .word 0x0001 */
    UINT16_C(0x0000), /* data:P_WAIT2-hi | .word 0x0000 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0602), /* stc-sr | stc sr,r6 */
    UINT16_C(0xD012), /* core:mov-l-pcrel | mov.l .+74,r0 */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0x7201), /* core:add-imm | add #1,r2 */
    UINT16_C(0x2022), /* core:mov-l-store | mov.l r2,@r0 */
    UINT16_C(0x72FF), /* core:add-imm | add #-1,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B0E), /* core:bf | bf .+32 */
    UINT16_C(0xD30F), /* core:mov-l-pcrel | mov.l .+64,r3 */
    UINT16_C(0x6332), /* core:mov-l-load | mov.l @r3,r3 */
    UINT16_C(0x1031), /* core:mov-l-disp-store | mov.l r3,@(4,r0) */
    UINT16_C(0x0342), /* stc-spc | stc spc,r3 */
    UINT16_C(0x1032), /* core:mov-l-disp-store | mov.l r3,@(8,r0) */
    UINT16_C(0x0332), /* stc-ssr | stc ssr,r3 */
    UINT16_C(0x1033), /* core:mov-l-disp-store | mov.l r3,@(12,r0) */
    UINT16_C(0x033A), /* stc-sgr | stc sgr,r3 */
    UINT16_C(0x1034), /* core:mov-l-disp-store | mov.l r3,@(16,r0) */
    UINT16_C(0x1065), /* core:mov-l-disp-store | mov.l r6,@(20,r0) */
    UINT16_C(0x1016), /* core:mov-l-disp-store | mov.l r1,@(24,r0) */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l .+46,r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1047), /* core:mov-l-disp-store | mov.l r4,@(28,r0) */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l .+38,r3 */
    UINT16_C(0xD509), /* core:mov-l-pcrel | mov.l .+40,r5 */
    UINT16_C(0x2351), /* core:mov-w-store | mov.w r5,@r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1048), /* core:mov-l-disp-store | mov.l r4,@(32,r0) */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0xD307), /* core:mov-l-pcrel | mov.l .+32,r3 */
    UINT16_C(0x323C), /* core:add | add r3,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B01), /* core:bf | bf .+6 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x002B), /* rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:H_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:H_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:H_INTEVT-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:H_INTEVT-hi | .word 0xFF00 */
    UINT16_C(0x0010), /* data:H_TCR-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:H_TCR-hi | .word 0xFFD8 */
    UINT16_C(0x0020), /* data:H_CLEAR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:H_CLEAR-hi | .word 0x0000 */
    UINT16_C(0xFF9D), /* data:H_NPARK-lo | .word 0xFF9D */
    UINT16_C(0xFFFF) /* data:H_NPARK-hi | .word 0xFFFF */
};

/* Stopped-timer probe guest (R11 to R14 and R4 address TCOR0, TCNT0, TCR0, TSTR and IPRA; R6 is 1 and R7 is 0). It sets IPRA level 8
 * (the initial IMASK 15 masks it), starts TCOR0 = TCNT0 = 1 at /4 with UNIE and clears STR0 with the masked request asserted, then
 * idles past the stale event; changes TPSC with STR0 clear; writes TCNT0 = 0 with STR0 clear; and lets UNF set with UNIE clear
 * while counting. It reaches its final branch-to-self after 434 retired instructions. */
static const uint16_t probe_timer_stopped_words[] = {
    UINT16_C(0xDB16), /* core:mov-l-pcrel | mov.l .+92,r11 */
    UINT16_C(0xDC17), /* core:mov-l-pcrel | mov.l .+94,r12 */
    UINT16_C(0xDD17), /* core:mov-l-pcrel | mov.l .+96,r13 */
    UINT16_C(0xDE18), /* core:mov-l-pcrel | mov.l .+98,r14 */
    UINT16_C(0xD418), /* core:mov-l-pcrel | mov.l .+100,r4 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0xD818), /* core:mov-l-pcrel | mov.l .+98,r8 */
    UINT16_C(0x2481), /* core:mov-w-store | mov.w r8,@r4 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE820), /* core:mov-imm | mov #32,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE323), /* core:mov-imm | mov #35,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xE328), /* core:mov-imm | mov #40,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0xE801), /* core:mov-imm | mov #1,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE346), /* core:mov-imm | mov #70,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0x2C72), /* core:mov-l-store | mov.l r7,@r12 */
    UINT16_C(0xE314), /* core:mov-imm | mov #20,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE323), /* core:mov-imm | mov #35,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x8000), /* data:P_IPRA1-lo | .word 0x8000 */
    UINT16_C(0x0000) /* data:P_IPRA1-hi | .word 0x0000 */
};

/* ---- hidden: every timer field after a split equals the whole run ---- */
#define PROBE_STORE_PC UINT32_C(0x8C010028)
#define PROBE_HANDLER_SECOND_PC UINT32_C(0x8C010102)
#define PROBE_RTE_PC UINT32_C(0x8C010148)
#define PROBE_PERIOD_BUDGET 368U
#define PROBE_PERIOD_WORDS (sizeof(probe_timer_period_words) / sizeof(probe_timer_period_words[0]))

/* Public state, system registers, bank and every timer field. */
static int hidden_equal(const db_machine *a, const db_machine *b) {
    return memcmp(a->state.gpr, b->state.gpr, sizeof(a->state.gpr)) == 0 && a->state.pc == b->state.pc &&
        a->state.retired == b->state.retired && a->state.pending_branch == b->state.pending_branch &&
        a->state.branch_target == b->state.branch_target && a->state.t == b->state.t && a->sr == b->sr &&
        a->ssr == b->ssr && a->spc == b->spc && a->sgr == b->sgr && a->vbr == b->vbr && a->expevt == b->expevt &&
        a->intevt == b->intevt && a->tra == b->tra && memcmp(a->bank, b->bank, sizeof(a->bank)) == 0 &&
        a->tmu_str0 == b->tmu_str0 && a->tmu_tcor == b->tmu_tcor && a->tmu_tcnt == b->tmu_tcnt &&
        a->tmu_tcr == b->tmu_tcr && a->tmu_ipra == b->tmu_ipra && a->tmu_armed == b->tmu_armed &&
        a->tmu_anchor == b->tmu_anchor && a->tmu_event == b->tmu_event && a->tmu_wake == b->tmu_wake &&
        memcmp(ram_bytes_const(a) + 0x10000, ram_bytes_const(b) + 0x10000, 0x20000U) == 0;
}

/* The structural timer invariants, restated from their definitions and not from the Core's own helpers: an armed event needs STR0,
 * no armed event lies in the past, the wake-up is 0 while a request is asserted (UNF and UNIE) and otherwise the armed event or
 * UINT64_MAX, and TCR0 and STR0 hold only supported values. Checked after every single step, so a stopped timer that arms or
 * fires, and a wake-up cache that is not refreshed or is refreshed too eagerly, fail at the step that caused them. */
static unsigned invariant_steps;

static int timer_invariants(const db_machine *m) {
    const int asserted = (m->tmu_tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE);
    const uint64_t wake = asserted ? 0U : m->tmu_armed != 0U ? m->tmu_event : UINT64_MAX;
    return (m->tmu_armed == 0U || m->tmu_str0 == 1U) && (m->tmu_armed == 0U || m->tmu_event >= m->state.retired) &&
        m->tmu_wake == wake && (m->tmu_tcr & ~(DB_TCR_UNF | DB_TCR_UNIE | DB_TCR_TPSC)) == 0U &&
        (m->tmu_tcr & DB_TCR_TPSC) <= 2U && m->tmu_str0 <= 1U;
}

static int group_hidden(void) {
    static uint8_t mark[PROBE_PERIOD_BUDGET + 1U];
    db_machine *stepper = NULL;
    db_machine *whole = NULL;
    db_machine *split = NULL;
    db_run_result run;
    uint64_t centers[24];
    size_t center_count = 0U;
    unsigned entries = 0U, rtes = 0U;
    int have_store = 0;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &stepper) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &whole) == DB_OK &&
          db_create(DB_SCENE_PROFILE_ID, &split) == DB_OK);
    CHECK(load_words(stepper, probe_timer_period_words, PROBE_PERIOD_WORDS) &&
          load_words(whole, probe_timer_period_words, PROBE_PERIOD_WORDS));
    for (uint32_t i = 0U; i < PROBE_PERIOD_BUDGET; ++i) {
        if (have_store == 0 && stepper->state.pc == PROBE_STORE_PC) {
            have_store = 1;
            centers[center_count++] = stepper->state.retired;
        }
        if (stepper->state.pc == PROBE_RTE_PC) {
            ++rtes;
            CHECK(center_count < 24U);
            centers[center_count++] = stepper->state.retired;
        }
        CHECK(db_run(stepper, 1U, &run) == DB_OK && run.retired == 1U);
        CHECK(timer_invariants(stepper));
        ++invariant_steps;
        if (stepper->state.pc == PROBE_HANDLER_SECOND_PC) {
            ++entries;
            CHECK(center_count < 24U);
            centers[center_count++] = stepper->state.retired - 1U;
        }
    }
    /* the windows hold exactly the three entries and three RTEs of the guest, and the machine is single-stepped to the same end */
    CHECK(have_store != 0 && entries == 3U && rtes == 3U);
    CHECK(db_run(whole, PROBE_PERIOD_BUDGET, &run) == DB_OK && run.retired == PROBE_PERIOD_BUDGET);
    CHECK(hidden_equal(whole, stepper));
    CHECK(whole->tmu_armed == 0U && whole->tmu_str0 == 0U);
    memset(mark, 0, sizeof(mark));
    mark[0] = 1U;
    mark[PROBE_PERIOD_BUDGET] = 1U;
    for (size_t c = 0U; c < center_count; ++c)
        for (int64_t d = -10; d <= 10; ++d) {
            const int64_t k = (int64_t)centers[c] + d;
            if (k >= 0 && k <= (int64_t)PROBE_PERIOD_BUDGET) mark[k] = 1U;
        }
    for (uint32_t k = 0U; k <= PROBE_PERIOD_BUDGET; ++k) {
        if (mark[k] == 0U) continue;
        CHECK(load_words(split, probe_timer_period_words, PROBE_PERIOD_WORDS));
        CHECK(db_run(split, k, &run) == DB_OK && db_run(split, PROBE_PERIOD_BUDGET - k, &run) == DB_OK);
        CHECK(hidden_equal(split, whole));
        ++hidden_splits;
    }
    db_destroy(stepper);
    db_destroy(whole);
    db_destroy(split);
    return 0;
}

/* ---- stopped: the invariants after every step of a guest that works with STR0 clear ---- */
#define PROBE_STOPPED_BUDGET 440U
#define PROBE_STOPPED_WORDS (sizeof(probe_timer_stopped_words) / sizeof(probe_timer_stopped_words[0]))

static int group_stopped(void) {
    db_machine *stepper = NULL;
    db_machine *whole = NULL;
    db_run_result run;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &stepper) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &whole) == DB_OK);
    CHECK(load_words(stepper, probe_timer_stopped_words, PROBE_STOPPED_WORDS) &&
          load_words(whole, probe_timer_stopped_words, PROBE_STOPPED_WORDS));
    CHECK(timer_invariants(stepper));
    for (uint32_t i = 0U; i < PROBE_STOPPED_BUDGET; ++i) {
        CHECK(db_run(stepper, 1U, &run) == DB_OK && run.retired == 1U && run.stop == DB_STOP_BUDGET);
        CHECK(timer_invariants(stepper));
        ++invariant_steps;
    }
    CHECK(db_run(whole, PROBE_STOPPED_BUDGET, &run) == DB_OK && run.retired == PROBE_STOPPED_BUDGET);
    CHECK(hidden_equal(whole, stepper));
    /* every period of the guest is over: the timer is stopped, nothing is armed and no request ever entered */
    CHECK(whole->tmu_str0 == 0U && whole->tmu_armed == 0U && whole->intevt == 0U);
    db_destroy(stepper);
    db_destroy(whole);
    return 0;
}

/* ---- atomic: a refused or faulting access leaves the whole struct and the scene memory unchanged, twice ---- */
typedef struct atomic_row {
    uint32_t address;
    uint32_t value;
    uint16_t word;
    db_stop stop;
} atomic_row;

/* TCR0 and TSTR refusals, then accesses that keep their LOAD_FAULT or STORE_FAULT. */
static const atomic_row atomic_rows[] = {
    {UINT32_C(0xFFD80010), UINT32_C(0x0003), UINT16_C(0x2121), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80010), UINT32_C(0x0007), UINT16_C(0x2121), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80010), UINT32_C(0x0008), UINT16_C(0x2121), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80010), UINT32_C(0x0010), UINT16_C(0x2121), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80010), UINT32_C(0x0040), UINT16_C(0x2121), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80010), UINT32_C(0x0080), UINT16_C(0x2121), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80010), UINT32_C(0x0200), UINT16_C(0x2121), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80004), UINT32_C(0x0002), UINT16_C(0x2120), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80004), UINT32_C(0x0004), UINT16_C(0x2120), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80004), UINT32_C(0x0080), UINT16_C(0x2120), DB_STOP_UNSUPPORTED_OPCODE},
    {UINT32_C(0xFFD80004), UINT32_C(0x0001), UINT16_C(0x2121), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD80004), UINT32_C(0x0001), UINT16_C(0x2122), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD80008), UINT32_C(0x0001), UINT16_C(0x2121), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD8000C), UINT32_C(0x0001), UINT16_C(0x2120), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD80010), UINT32_C(0x0001), UINT16_C(0x2122), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD80010), UINT32_C(0x0001), UINT16_C(0x2120), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD00004), UINT32_C(0x0001), UINT16_C(0x2122), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD00004), UINT32_C(0x0001), UINT16_C(0x2120), DB_STOP_STORE_FAULT},
    {UINT32_C(0xFFD80004), UINT32_C(0x0000), UINT16_C(0x6211), DB_STOP_LOAD_FAULT},
    {UINT32_C(0xFFD80008), UINT32_C(0x0000), UINT16_C(0x6210), DB_STOP_LOAD_FAULT},
    {UINT32_C(0xFFD8000C), UINT32_C(0x0000), UINT16_C(0x6211), DB_STOP_LOAD_FAULT},
    {UINT32_C(0xFFD80010), UINT32_C(0x0000), UINT16_C(0x6212), DB_STOP_LOAD_FAULT},
    {UINT32_C(0xFFD00004), UINT32_C(0x0000), UINT16_C(0x6210), DB_STOP_LOAD_FAULT},
    {UINT32_C(0xFFD00004), UINT32_C(0x0000), UINT16_C(0x6212), DB_STOP_LOAD_FAULT},
    {UINT32_C(0xFFD80009), UINT32_C(0x0000), UINT16_C(0x6211), DB_STOP_LOAD_FAULT},
    {UINT32_C(0xFFD80000), UINT32_C(0x0001), UINT16_C(0x2120), DB_STOP_STORE_FAULT},
    {UINT32_C(0x1FD80004), UINT32_C(0x0001), UINT16_C(0x2120), DB_STOP_STORE_FAULT},
};

static uint8_t saved_vram[DB_SCENE_VRAM_SIZE];
static uint8_t saved_sound[DB_AICA_SOUND_SIZE];
static uint8_t saved_ram[0x40000];

static int group_atomic(void) {
    uint16_t words[14];
    db_machine *machine = NULL;
    db_machine before;
    db_run_result run;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < sizeof(atomic_rows) / sizeof(atomic_rows[0]); ++i) {
        for (unsigned running = 0U; running < 2U; ++running) {
            const atomic_row *row = &atomic_rows[i];
            memset(words, 0, sizeof(words));
            words[0] = UINT16_C(0xD104);
            words[1] = UINT16_C(0xD205);
            words[2] = row->word;
            words[3] = words[4] = UINT16_C(0x0009);
            words[10] = (uint16_t)(row->address & UINT32_C(0xFFFF));
            words[11] = (uint16_t)(row->address >> 16U);
            words[12] = (uint16_t)(row->value & UINT32_C(0xFFFF));
            words[13] = (uint16_t)(row->value >> 16U);
            CHECK(load_words(machine, words, 14U));
            CHECK(db_run(machine, 2U, &run) == DB_OK && run.retired == 2U);
            if (running != 0U) {
                /* a timer in flight: counting at /16 with a request not yet due */
                machine->tmu_str0 = 1U;
                machine->tmu_tcor = 7U;
                machine->tmu_tcnt = 5U;
                machine->tmu_tcr = UINT32_C(0x21);
                machine->tmu_ipra = UINT32_C(0x8000);
                machine->tmu_anchor = 3U;
                machine->tmu_event = 3U + 64U * 6U;
                machine->tmu_armed = 1U;
                machine->tmu_wake = machine->tmu_event;
            }
            memcpy(&before, machine, sizeof(before));
            memcpy(saved_ram, machine->scene_ram, sizeof(saved_ram));
            memcpy(saved_vram, machine->scene_vram, sizeof(saved_vram));
            memcpy(saved_sound, machine->scene_sound_ram, sizeof(saved_sound));
            for (unsigned twice = 0U; twice < 2U; ++twice) {
                CHECK(db_run(machine, 1U, &run) == DB_OK && run.stop == row->stop && run.retired == 0U);
                CHECK(memcmp(&before, machine, sizeof(before)) == 0);
                CHECK(memcmp(saved_ram, machine->scene_ram, sizeof(saved_ram)) == 0);
                CHECK(memcmp(saved_vram, machine->scene_vram, sizeof(saved_vram)) == 0);
                CHECK(memcmp(saved_sound, machine->scene_sound_ram, sizeof(saved_sound)) == 0);
                ++atomic_checks;
            }
        }
    }
    db_destroy(machine);
    return 0;
}

/* ---- saturation: UINT64_MAX is never wrapped past ---- */
static int group_saturation(void) {
    static const uint16_t guest[] = {UINT16_C(0xD104), UINT16_C(0xD205), UINT16_C(0x2120), UINT16_C(0x0009), UINT16_C(0x0009),
                                    UINT16_C(0x0009), UINT16_C(0), UINT16_C(0), UINT16_C(0), UINT16_C(0),
                                    UINT16_C(0x0004), UINT16_C(0xFFD8), UINT16_C(0x0001), UINT16_C(0)};
    const uint64_t span = UINT64_C(4294967296) * UINT64_C(256); /* (TCOR0 0xFFFFFFFF + 1) at /64 */
    db_machine *machine = NULL;
    db_run_result run;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, guest, sizeof(guest) / sizeof(guest[0])));
    /* a count of zero is one tick, never none: TCNT0 0 at /4 arms for exactly 16 retired instructions, and the span
     * comparison against the room left below UINT64_MAX is exact at that smallest span */
    machine->tmu_tcor = machine->tmu_tcnt = 0U;
    machine->tmu_tcr = 0U;
    tmu_arm(machine, 5U);
    CHECK(machine->tmu_armed == 1U && machine->tmu_event == UINT64_C(5) + 16U);
    tmu_arm(machine, UINT64_MAX - 16U);
    CHECK(machine->tmu_armed == 1U && machine->tmu_event == UINT64_MAX);
    tmu_arm(machine, UINT64_MAX - 15U);
    CHECK(machine->tmu_armed == 0U);
    machine->tmu_tcor = machine->tmu_tcnt = UINT32_MAX;
    machine->tmu_tcr = UINT32_C(2);
    /* far from the limit: the event is exactly the anchor plus 2^32 ticks of 256 */
    tmu_arm(machine, 5U);
    CHECK(machine->tmu_armed == 1U && machine->tmu_event == UINT64_C(5) + span);
    /* the event lands exactly on UINT64_MAX: armed, no wrap */
    tmu_arm(machine, UINT64_MAX - span);
    CHECK(machine->tmu_armed == 1U && machine->tmu_event == UINT64_MAX);
    /* one more and it would pass UINT64_MAX: disarmed instead of wrapping, and no wake-up */
    tmu_arm(machine, UINT64_MAX - span + 1U);
    CHECK(machine->tmu_armed == 0U);
    machine->tmu_str0 = 1U;
    tmu_refresh(machine);
    CHECK(machine->tmu_wake == UINT64_MAX);
    /* a TSTR store retiring at UINT64_MAX - 1 anchors at UINT64_MAX and has no event within the 64-bit range */
    machine->tmu_str0 = 0U;
    machine->tmu_armed = 0U;
    machine->tmu_wake = UINT64_MAX;
    machine->state.retired = UINT64_MAX - 3U;
    CHECK(db_run(machine, 2U, &run) == DB_OK && run.retired == 2U);
    CHECK(db_run(machine, 1U, &run) == DB_OK && run.stop == DB_STOP_BUDGET && run.retired == 1U);
    CHECK(machine->state.retired == UINT64_MAX && machine->tmu_str0 == 1U && machine->tmu_anchor == UINT64_MAX);
    CHECK(machine->tmu_armed == 0U && machine->tmu_wake == UINT64_MAX);
    CHECK(tmu_count(machine, UINT64_MAX) == UINT32_MAX);
    CHECK(db_run(machine, 1U, &run) == DB_LIMIT_EXCEEDED);
    /* a running timer whose anchor is far in the past still reads without wrapping near the limit */
    machine->tmu_anchor = UINT64_MAX - UINT64_C(1000);
    machine->tmu_tcnt = UINT32_C(2);
    machine->tmu_tcr = 0U;
    CHECK(tmu_count(machine, UINT64_MAX) == 0U);
    machine->tmu_tcnt = UINT32_C(0xFFFFFFFF);
    machine->tmu_tcr = UINT32_C(2);
    CHECK(tmu_count(machine, UINT64_MAX) == UINT32_C(0xFFFFFFFF) - 3U);
    db_destroy(machine);
    return 0;
}

/* ---- init: reset and load restore every timer field ---- */
static int timer_fields_reset(const db_machine *m) {
    return m->tmu_tcor == UINT32_MAX && m->tmu_tcnt == UINT32_MAX && m->tmu_str0 == 0U && m->tmu_tcr == 0U &&
        m->tmu_ipra == 0U && m->tmu_armed == 0U && m->tmu_anchor == 0U && m->tmu_event == 0U && m->tmu_wake == UINT64_MAX &&
        m->sr == (UINT32_C(0x400000F0) & ~UINT32_C(1)) && m->ssr == 0U && m->spc == 0U && m->sgr == 0U && m->vbr == 0U &&
        m->expevt == 0U && m->intevt == 0U && m->tra == 0U;
}

static void scribble(db_machine *m) {
    m->tmu_tcor = 1U;
    m->tmu_tcnt = 2U;
    m->tmu_str0 = 1U;
    m->tmu_tcr = UINT32_C(0x121);
    m->tmu_ipra = UINT32_C(0xF000);
    m->tmu_armed = 1U;
    m->tmu_anchor = 77U;
    m->tmu_event = 99U;
    m->tmu_wake = 0U;
    m->sr = UINT32_C(0x70000000);
    m->ssr = m->spc = m->sgr = m->vbr = UINT32_C(0xA5A5A5A4);
    m->expevt = m->intevt = m->tra = UINT32_C(0x5A5A5A5A);
}

static int group_init(void) {
    static const uint16_t nops[] = {UINT16_C(0x0009), UINT16_C(0x0009)};
    db_machine *machine = NULL;
    db_machine *other = NULL;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &other) == DB_OK);
    CHECK(load_words(machine, nops, 2U) && load_words(other, nops, 2U));
    CHECK(timer_fields_reset(machine) && timer_fields_reset(other));
    scribble(machine);
    CHECK(!timer_fields_reset(machine) && timer_fields_reset(other));
    CHECK(db_reset(machine) == DB_OK && timer_fields_reset(machine));
    scribble(machine);
    CHECK(load_words(machine, nops, 2U) && timer_fields_reset(machine));
    db_destroy(machine);
    db_destroy(other);
    return 0;
}

typedef struct probe_group {
    const char *name;
    int (*run)(void);
} probe_group;

static const probe_group groups[] = {
    {"observer", group_observer},
    {"hidden", group_hidden},
    {"stopped", group_stopped},
    {"atomic", group_atomic},
    {"saturation", group_saturation},
    {"init", group_init},
};

int main(int argc, char **argv) {
    const char *only = NULL;
    if (argc == 3 && strcmp(argv[1], "--group") == 0) {
        only = argv[2];
    } else if (argc != 1) {
        (void)fprintf(stderr, "usage: %s [--group NAME]\n", argv[0]);
        return 2;
    }
    unsigned ran = 0U;
    for (size_t i = 0U; i < sizeof(groups) / sizeof(groups[0]); ++i) {
        if (only != NULL && strcmp(only, groups[i].name) != 0) continue;
        current_group = groups[i].name;
        if (groups[i].run() != 0) return 1;
        ++ran;
    }
    if (ran == 0U) {
        (void)fprintf(stderr, "unknown group: %s\n", only != NULL ? only : "(none)");
        return 2;
    }
    if (only == NULL)
        (void)printf("PASS: timer_state_probe observer=%u hidden-splits=%u invariant-steps=%u atomic=%u saturation=pass init=pass\n",
                     observer_refused, hidden_splits, invariant_steps, atomic_checks);
    else
        (void)printf("PASS: timer_state_probe group %s\n", only);
    return 0;
}
