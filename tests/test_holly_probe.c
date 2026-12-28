/* Same-source private boundary probe for the Holly and SPG state: no public state setter or test ABI. It includes the Core
 * source and reads hidden fields directly, so it is an implementation-aware regression and atomicity check of this Core, not an
 * oracle (the literal oracle is tests/test_holly_state.c). Groups are selected with --group NAME; with no argument every group
 * runs in order and the final line carries the counted results.
 *   atomic: every refusal row of the video profile stop table, each as the last access of a small guest: the whole machine struct,
 *           the RAM, the video memory and the sound memory are unchanged after the refused instruction, twice, with the SPG stopped
 *           and running (rows whose refusal is the first access) and with TMU0 idle and in flight.
 *   hidden: every Holly and TMU field, the public state and the mailbox after run(k) + run(n - k) equal run(n) for every k within
 *           three of each event, entry and return of a guest that enters for the timer and for the SPG.
 *   reset:  db_reset and db_load restore every Holly and TMU field to its reset value; the wake-up is UINT64_MAX.
 *   static: no file-scope mutable variable in the Holly unit or the Core unit that holds the timer, so no state is shared between
 *           instances; a planted text with one is refused. */
#include "../src/dreamblast.c"
#include <stdio.h>
#include "../src/db_cpu.c"
#include "../src/db_fpu.c"
#include "../src/db_holly.c"
#include "../src/db_gd_sys.c"
#include "../src/db_gd_g1.c"
#include "../src/db_boot.c"

#ifndef DB_PROBE_SOURCE_DIR
#define DB_PROBE_SOURCE_DIR "src"
#endif

static const char *current_group = "none";

#define CHECK(c) do { \
    if (!(c)) { \
        (void)fprintf(stderr, "FAIL group=%s %s:%d: %s\n", current_group, __FILE__, __LINE__, #c); \
        return 1; \
    } \
} while (0)

#define PROBE_ENTRY UINT32_C(0x8C010000)
#define PROBE_IMAGE_WORDS 560U
#define PROBE_HANDLER_WORD 512U /* VBR 0x8C00FE00 plus 0x600 is 0x8C010400, word 512 of the image */
#define PROBE_CLOCK_LITERAL_WORD 504U
#define PROBE_PROLOGUE_WORDS 4U
#define PROBE_TOTAL UINT64_C(1700000) /* past the in event of pair A and both handler runs, before the next event */
#define PROBE_VECTOR UINT32_C(0x8C010400)

/* The clock prologue and its two longs: the display control store with bit 23 set, then the guest at word 4. */
static const uint16_t suite_probe_clock_prologue_words[] = {
    UINT16_C(0xD0FB), /* core:mov-l-pcrel | mov.l .+1008,r0 */
    UINT16_C(0xD1FC), /* core:mov-l-pcrel | mov.l .+1010,r1 */
    UINT16_C(0x2012), /* core:mov-l-store | mov.l r1,@r0 */
    UINT16_C(0x0009)  /* core:nop | nop */
};

static const uint16_t suite_probe_clock_literal_words[] = {
    UINT16_C(0x8044), /* data:fb-r-ctrl-address-lo | .word 0x8044 */
    UINT16_C(0xA05F), /* data:fb-r-ctrl-address-hi | .word 0xA05F */
    UINT16_C(0x0005), /* data:fb-r-ctrl-value-lo | .word 0x0005 */
    UINT16_C(0x0080)  /* data:fb-r-ctrl-value-hi | .word 0x0080 */ /* bit 23 set, guest-fb-r-ctrl-store */
};

/* The step guest: four slots of an address load, a value load and one access word, patched per row. */
static const uint16_t suite_probe_steps_words[] = {
    UINT16_C(0xD106), /* core:mov-l-pcrel | mov.l @(24,pc),r1 */ /* address of slot 0, the patched datum */
    UINT16_C(0xD207), /* core:mov-l-pcrel | mov.l @(28,pc),r2 */ /* value of slot 0, the patched datum */
    UINT16_C(0x2122), /* core:mov-l-store | mov.l r2,@r1 */ /* access of slot 0, the patched word */
    UINT16_C(0xD107), /* core:mov-l-pcrel | mov.l @(28,pc),r1 */ /* address of slot 1, the patched datum */
    UINT16_C(0xD207), /* core:mov-l-pcrel | mov.l @(28,pc),r2 */ /* value of slot 1, the patched datum */
    UINT16_C(0x2122), /* core:mov-l-store | mov.l r2,@r1 */ /* access of slot 1, the patched word */
    UINT16_C(0xD107), /* core:mov-l-pcrel | mov.l @(28,pc),r1 */ /* address of slot 2, the patched datum */
    UINT16_C(0xD208), /* core:mov-l-pcrel | mov.l @(32,pc),r2 */ /* value of slot 2, the patched datum */
    UINT16_C(0x2122), /* core:mov-l-store | mov.l r2,@r1 */ /* access of slot 2, the patched word */
    UINT16_C(0xD108), /* core:mov-l-pcrel | mov.l @(32,pc),r1 */ /* address of slot 3, the patched datum */
    UINT16_C(0xD208), /* core:mov-l-pcrel | mov.l @(32,pc),r2 */ /* value of slot 3, the patched datum */
    UINT16_C(0x2122), /* core:mov-l-store | mov.l r2,@r1 */ /* access of slot 3, the patched word */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:addr0-lo | .word 0x0000 */ /* the patched address */
    UINT16_C(0x0000), /* data:addr0-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:val0-lo | .word 0x0000 */ /* the patched value */
    UINT16_C(0x0000), /* data:val0-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:addr1-lo | .word 0x0000 */ /* the patched address */
    UINT16_C(0x0000), /* data:addr1-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:val1-lo | .word 0x0000 */ /* the patched value */
    UINT16_C(0x0000), /* data:val1-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:addr2-lo | .word 0x0000 */ /* the patched address */
    UINT16_C(0x0000), /* data:addr2-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:val2-lo | .word 0x0000 */ /* the patched value */
    UINT16_C(0x0000), /* data:val2-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:addr3-lo | .word 0x0000 */ /* the patched address */
    UINT16_C(0x0000), /* data:addr3-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:val3-lo | .word 0x0000 */ /* the patched value */
    UINT16_C(0x0000)  /* data:val3-hi | .word 0x0000 */
};

/* The COIN guest of the state suite: IML6 NRM, TMU0 and the SPG all running, one handler that logs every entry. */
static const uint16_t suite_probe_coin_words[] = {
    UINT16_C(0xD815), /* core:mov-l-pcrel | mov.l @(84,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xD915), /* core:mov-l-pcrel | mov.l @(84,pc),r9 */ /* mailbox */
    UINT16_C(0xD116), /* core:mov-l-pcrel | mov.l @(88,pc),r1 */ /* initial log pointer */
    UINT16_C(0x2912), /* core:mov-l-store | mov.l r1,@r9 */ /* log pointer at mailbox word 0 */
    UINT16_C(0xDA16), /* core:mov-l-pcrel | mov.l @(88,pc),r10 */ /* IPRA address */
    UINT16_C(0xD216), /* core:mov-l-pcrel | mov.l @(88,pc),r2 */ /* IPRA value, the patched datum */
    UINT16_C(0x2A21), /* core:mov-w-store | mov.w r2,@r10 */ /* TMU0 level */
    UINT16_C(0xDB16), /* core:mov-l-pcrel | mov.l @(88,pc),r11 */ /* TCNT0 address */
    UINT16_C(0xD317), /* core:mov-l-pcrel | mov.l @(92,pc),r3 */ /* TCNT0 value, the patched datum */
    UINT16_C(0x2B32), /* core:mov-l-store | mov.l r3,@r11 */ /* TCNT0 = n */
    UINT16_C(0xDC17), /* core:mov-l-pcrel | mov.l @(92,pc),r12 */ /* TCR0 address */
    UINT16_C(0xE320), /* core:mov-imm | mov #32,r3 */
    UINT16_C(0x2C31), /* core:mov-w-store | mov.w r3,@r12 */ /* TCR0 = UNIE, /4 */
    UINT16_C(0xDD16), /* core:mov-l-pcrel | mov.l @(88,pc),r13 */ /* IML6 NRM address */
    UINT16_C(0xD417), /* core:mov-l-pcrel | mov.l @(92,pc),r4 */ /* IML6 value, the patched datum */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */
    UINT16_C(0xDB17), /* core:mov-l-pcrel | mov.l @(92,pc),r11 */ /* ISTNRM address */
    UINT16_C(0xD217), /* core:mov-l-pcrel | mov.l @(92,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC17), /* core:mov-l-pcrel | mov.l @(92,pc),r12 */ /* vint */
    UINT16_C(0xD318), /* core:mov-l-pcrel | mov.l @(96,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD18), /* core:mov-l-pcrel | mov.l @(96,pc),r13 */ /* load */
    UINT16_C(0xD418), /* core:mov-l-pcrel | mov.l @(96,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store */
    UINT16_C(0xDE18), /* core:mov-l-pcrel | mov.l @(96,pc),r14 */ /* TSTR address */
    UINT16_C(0xD619), /* core:mov-l-pcrel | mov.l @(100,pc),r6 */ /* TSTR value, the patched datum */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */ /* TSTR store */
    UINT16_C(0xD714), /* core:mov-l-pcrel | mov.l @(80,pc),r7 */ /* SR with MD, IMASK 0 */
    UINT16_C(0x470E), /* ldc-sr | ldc r7,sr */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:log-pointer-lo | .word 0x0008 */
    UINT16_C(0x8C02), /* data:log-pointer-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:ipra-address-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:ipra-address-hi | .word 0xFFD0 */
    UINT16_C(0x0000), /* data:ipra-value-lo | .word 0x0000 */ /* the patched halfword */
    UINT16_C(0x0000), /* data:ipra-value-hi | .word 0x0000 */
    UINT16_C(0x000C), /* data:tcnt0-address-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:tcnt0-address-hi | .word 0xFFD8 */
    UINT16_C(0x0000), /* data:tcnt0-value-lo | .word 0x0000 */ /* the patched value, both halfwords */
    UINT16_C(0x0000), /* data:tcnt0-value-hi | .word 0x0000 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:tcr0-address-hi | .word 0xFFD8 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */ /* the patched halfword */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0004), /* data:tstr-address-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:tstr-address-hi | .word 0xFFD8 */
    UINT16_C(0x0000), /* data:tstr-value-lo | .word 0x0000 */ /* the patched halfword */
    UINT16_C(0x0000), /* data:tstr-value-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:sr-md1-lo | .word 0x0000 */
    UINT16_C(0x4000)  /* data:sr-md1-hi | .word 0x4000 */
};

static const uint16_t suite_probe_coin_handler_words[] = {
    UINT16_C(0xD00D), /* core:mov-l-pcrel | mov.l @(52,pc),r0 */ /* mailbox address */
    UINT16_C(0x6102), /* core:mov-l-load | mov.l @r0,r1 */ /* the log pointer */
    UINT16_C(0xD40D), /* core:mov-l-pcrel | mov.l @(52,pc),r4 */ /* INTEVT address */
    UINT16_C(0x6442), /* core:mov-l-load | mov.l @r4,r4 */ /* INTEVT */
    UINT16_C(0x2142), /* core:mov-l-store | mov.l r4,@r1 */ /* INTEVT into the log, the fifth instruction */
    UINT16_C(0x0542), /* stc-spc | stc spc,r5 */
    UINT16_C(0x1151), /* core:mov-l-disp-store | mov.l r5,@(4,r1) */ /* SPC into the log */
    UINT16_C(0xD50C), /* core:mov-l-pcrel | mov.l @(48,pc),r5 */ /* 0x400 */
    UINT16_C(0x2458), /* core:tst-reg | tst r5,r4 */ /* T when INTEVT shares no bit with 0x400 */
    UINT16_C(0x8B03), /* core:bf | bf .+10 */ /* T clear: the timer path */
    UINT16_C(0xD20B), /* core:mov-l-pcrel | mov.l @(44,pc),r2 */ /* ISTNRM address */
    UINT16_C(0xD70C), /* core:mov-l-pcrel | mov.l @(48,pc),r7 */ /* value 8 */
    UINT16_C(0xA003), /* core:bra | bra .+10 */ /* to the common tail */
    UINT16_C(0x2272), /* core:mov-l-store | mov.l r7,@r2 */ /* slot: acknowledge bit 3 */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l @(44,pc),r3 */ /* TCR0 address */
    UINT16_C(0xE720), /* core:mov-imm | mov #32,r7 */
    UINT16_C(0x2371), /* core:mov-w-store | mov.w r7,@r3 */ /* clear UNF, keep UNIE */
    UINT16_C(0xD208), /* core:mov-l-pcrel | mov.l @(32,pc),r2 */ /* ISTNRM address */
    UINT16_C(0x6222), /* core:mov-l-load | mov.l @r2,r2 */ /* ISTNRM after the acknowledge */
    UINT16_C(0x1122), /* core:mov-l-disp-store | mov.l r2,@(8,r1) */ /* ISTNRM into the log */
    UINT16_C(0xD308), /* core:mov-l-pcrel | mov.l @(32,pc),r3 */ /* TCR0 address */
    UINT16_C(0x6331), /* core:mov-w-load | mov.w @r3,r3 */ /* TCR0 after the acknowledge */
    UINT16_C(0x1133), /* core:mov-l-disp-store | mov.l r3,@(12,r1) */ /* TCR0 into the log */
    UINT16_C(0x7110), /* core:add-imm | add #16,r1 */ /* four words per entry */
    UINT16_C(0x2012), /* core:mov-l-store | mov.l r1,@r0 */ /* the moved pointer */
    UINT16_C(0x002B), /* core:rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:intevt-address-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:intevt-address-hi | .word 0xFF00 */
    UINT16_C(0x0400), /* data:mask-tmu-lo | .word 0x0400 */
    UINT16_C(0x0000), /* data:mask-tmu-hi | .word 0x0000 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:ist-clear-bit3-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:ist-clear-bit3-hi | .word 0x0000 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8)  /* data:tcr0-address-hi | .word 0xFFD8 */
};

#define PROBE_COIN_WORDS 82U
#define PROBE_COIN_IPRA 52U
#define PROBE_COIN_TCNT 56U
#define PROBE_COIN_IML 62U
#define PROBE_COIN_TSTR 78U
#define PROBE_STEPS_WORDS 30U
#define PROBE_STEPS_ADDR 14U /* word of the first address literal; the value literal is two words after it, the next slot four */
#define PROBE_STEPS_OP 2U /* word of the first access, the next slot three after it */

typedef struct probe_patch {
    unsigned index;
    uint32_t value;
    int wide;
} probe_patch;

/* Builds the image (clock prologue, guest at word 4, handler at word 512) and loads it. A guest that is not clocked keeps the
 * prologue but with its store replaced by a nop. */
static int probe_load(db_machine *machine, const uint16_t *guest, size_t count, const uint16_t *handler, size_t handler_count,
                      const probe_patch *patches, size_t patch_count, int clocked) {
    uint16_t words[PROBE_IMAGE_WORDS];
    uint8_t bytes[PROBE_IMAGE_WORDS * 2U];
    if (PROBE_PROLOGUE_WORDS + count > PROBE_CLOCK_LITERAL_WORD || handler_count > PROBE_IMAGE_WORDS - PROBE_HANDLER_WORD) return 0;
    memset(words, 0, sizeof(words));
    memcpy(words, suite_probe_clock_prologue_words, sizeof(suite_probe_clock_prologue_words));
    if (clocked == 0) words[2] = UINT16_C(0x0009);
    memcpy(words + PROBE_CLOCK_LITERAL_WORD, suite_probe_clock_literal_words, sizeof(suite_probe_clock_literal_words));
    memcpy(words + PROBE_PROLOGUE_WORDS, guest, count * sizeof(uint16_t));
    if (handler != NULL) memcpy(words + PROBE_HANDLER_WORD, handler, handler_count * sizeof(uint16_t));
    for (size_t i = 0U; i < patch_count; ++i) {
        words[PROBE_PROLOGUE_WORDS + patches[i].index] = (uint16_t)(patches[i].value & 0xffffU);
        if (patches[i].wide != 0) words[PROBE_PROLOGUE_WORDS + patches[i].index + 1U] = (uint16_t)(patches[i].value >> 16U);
    }
    for (size_t i = 0U; i < PROBE_IMAGE_WORDS; ++i) {
        bytes[2U * i] = (uint8_t)(words[i] & 0xffU);
        bytes[2U * i + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, sizeof(bytes), PROBE_ENTRY, PROBE_ENTRY) == DB_OK;
}

/* Runs in calls of at most DB_MAX_BUDGET until the retired count reaches the target. */
static int probe_run_to(db_machine *machine, uint64_t target) {
    while (machine->state.retired < target) {
        db_run_result run;
        const uint64_t left = target - machine->state.retired;
        const uint32_t budget = left > UINT64_C(1000000) ? UINT32_C(1000000) : (uint32_t)left;
        CHECK(db_run(machine, budget, &run) == DB_OK && run.stop == DB_STOP_BUDGET && run.retired == budget);
    }
    return 0;
}

static unsigned atomic_checks;
static unsigned hidden_splits;

/* ---- atomic ---- */
#define PROBE_CLOCKED 0U
#define PROBE_UNCLOCKED 1U

typedef struct probe_access {
    unsigned load; /* 1: a load into r7, 0: a store of the value */
    unsigned width; /* bytes */
    uint32_t address;
    uint32_t value;
} probe_access;

typedef struct probe_row {
    const char *id; /* the id of the stop table row */
    unsigned mode;
    db_stop stop;
    int stop_step;
    unsigned count;
    probe_access steps[4];
} probe_row;

static const probe_row probe_rows[] = {
    {"iml6-bit5", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F6930), UINT32_C(0x00000020)}}},
    {"iml2-bit5", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F6910), UINT32_C(0x00000020)}}},
    {"iml4-bit5", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F6920), UINT32_C(0x00000020)}}},
    {"iml2-bit0", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F6910), UINT32_C(0x00000001)}}},
    {"iml4-bit31", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F6920), UINT32_C(0x80000000)}}},
    {"status-write", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F810C), UINT32_C(0x020C0359)}}},
    {"different-load-running", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 2, 3U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150104)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020C0359)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020B0359)}}},
    {"different-vint-running", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 2, 3U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150104)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020C0359)}, {0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150208)}}},
    {"stray-load-bits", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x060C0359)}}},
    {"stray-vint-bits", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, 1U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x04150104)}}},
    {"line-above-vcount", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, 2U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150258)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020C0359)}}},
    {"pal-vint-line-623", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, 2U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x0015026F)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020C0359)}}},
    {"hblank-int-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F80C8), UINT32_C(0x00000000)}}},
    {"hblank-int-load", PROBE_CLOCKED, DB_STOP_LOAD_FAULT, 0, 1U, {{1U, 4, UINT32_C(0xA05F80C8), 0U}}},
    {"iml2-ext-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F6914), UINT32_C(0x00000000)}}},
    {"iml2-err-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F6918), UINT32_C(0x00000000)}}},
    {"iml4-ext-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F6924), UINT32_C(0x00000000)}}},
    {"iml4-err-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F6928), UINT32_C(0x00000000)}}},
    {"iml6-ext-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F6934), UINT32_C(0x00000000)}}},
    {"iml6-err-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F6938), UINT32_C(0x00000000)}}},
    {"istnrm-word-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 2, UINT32_C(0xA05F6900), UINT32_C(0x00000000)}}},
    {"istnrm-byte-load", PROBE_CLOCKED, DB_STOP_LOAD_FAULT, 0, 1U, {{1U, 1, UINT32_C(0xA05F6900), 0U}}},
    {"istnrm-unaligned-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F6902), UINT32_C(0x00000000)}}},
    {"istnrm-unaligned-load", PROBE_CLOCKED, DB_STOP_LOAD_FAULT, 0, 1U, {{1U, 4, UINT32_C(0xA05F6902), 0U}}},
    {"spg-status-byte-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 1, UINT32_C(0xA05F810C), UINT32_C(0x00000000)}}},
    {"spg-load-half-load", PROBE_CLOCKED, DB_STOP_LOAD_FAULT, 0, 1U, {{1U, 2, UINT32_C(0xA05F80D8), 0U}}},
    {"iml6-half-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 2, UINT32_C(0xA05F6930), UINT32_C(0x00000008)}}},
    {"spg-vint-unaligned-load", PROBE_CLOCKED, DB_STOP_LOAD_FAULT, 0, 1U, {{1U, 4, UINT32_C(0xA05F80CE), 0U}}},
    {"sof2-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F8054), UINT32_C(0x00000000)}}},
    {"border-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F8040), UINT32_C(0x00000000)}}},
    {"spg-control-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA05F80D0), UINT32_C(0x00000000)}}},
    {"spg-control-load", PROBE_CLOCKED, DB_STOP_LOAD_FAULT, 0, 1U, {{1U, 4, UINT32_C(0xA05F80D0), 0U}}},
    {"vram-alias-store", PROBE_CLOCKED, DB_STOP_STORE_FAULT, 0, 1U, {{0U, 4, UINT32_C(0xA4000000), UINT32_C(0x00000000)}}},
    {"pal-load-vcount-624", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, 2U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x0015026F)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x0270035F)}}},
    {"load-vcount-523", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, 2U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150104)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020B0359)}}},
    {"load-clock-never-written", PROBE_UNCLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, 2U, {{0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150104)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020C0359)}}},
    {"load-clock-bit-clear", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 2, 3U, {{0U, 4, UINT32_C(0xA05F8044), UINT32_C(0x00000005)}, {0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150104)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020C0359)}}},
    {"clock-bit-cleared-running", PROBE_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 3, 4U, {{0U, 4, UINT32_C(0xA05F8044), UINT32_C(0x00800005)}, {0U, 4, UINT32_C(0xA05F80CC), UINT32_C(0x00150104)}, {0U, 4, UINT32_C(0xA05F80D8), UINT32_C(0x020C0359)}, {0U, 4, UINT32_C(0xA05F8044), UINT32_C(0x00000005)}}}

};

static uint16_t probe_op(const probe_access *access) {
    if (access->load != 0U) return access->width == 4U ? UINT16_C(0x6712) : access->width == 2U ? UINT16_C(0x6711) : UINT16_C(0x6710);
    return access->width == 4U ? UINT16_C(0x2122) : access->width == 2U ? UINT16_C(0x2121) : UINT16_C(0x2120);
}

static uint8_t saved_ram[DB_SCENE_RAM_SIZE];
static uint8_t saved_vram[DB_SCENE_VRAM_SIZE];
static uint8_t saved_sound[DB_AICA_SOUND_SIZE];
static db_machine before_machine;

static int atomic_case(db_machine *machine, const probe_row *row, unsigned running, unsigned flight) {
    probe_patch patches[12];
    db_run_result run;
    const uint64_t to_access = 3U * (uint64_t)row->stop_step + 2U;
    for (unsigned slot = 0U; slot < 4U; ++slot) {
        const int used = slot < row->count;
        patches[3U * slot].index = PROBE_STEPS_ADDR + 4U * slot;
        patches[3U * slot].value = used ? row->steps[slot].address : 0U;
        patches[3U * slot].wide = 1;
        patches[3U * slot + 1U].index = PROBE_STEPS_ADDR + 2U + 4U * slot;
        patches[3U * slot + 1U].value = used ? row->steps[slot].value : 0U;
        patches[3U * slot + 1U].wide = 1;
        patches[3U * slot + 2U].index = PROBE_STEPS_OP + 3U * slot;
        patches[3U * slot + 2U].value = used ? probe_op(&row->steps[slot]) : UINT16_C(0x0009);
        patches[3U * slot + 2U].wide = 0;
    }
    CHECK(probe_load(machine, suite_probe_steps_words, PROBE_STEPS_WORDS, NULL, 0U, patches, 12U, row->mode == PROBE_CLOCKED));
    CHECK(db_run(machine, PROBE_PROLOGUE_WORDS, &run) == DB_OK && run.retired == PROBE_PROLOGUE_WORDS);
    if (running != 0U) {
        CHECK(holly_write(machine, 6, UINT32_C(0x00150104)) != 0 && holly_write(machine, 7, UINT32_C(0x020C0359)) != 0);
        CHECK(machine->holly.running == 1U);
    }
    if (flight != 0U) {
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
    CHECK(db_run(machine, (uint32_t)to_access, &run) == DB_OK && run.retired == to_access && run.stop == DB_STOP_BUDGET);
    memcpy(&before_machine, machine, sizeof(before_machine));
    memcpy(saved_ram, machine->scene_ram, sizeof(saved_ram));
    memcpy(saved_vram, machine->scene_vram, sizeof(saved_vram));
    memcpy(saved_sound, machine->scene_sound_ram, sizeof(saved_sound));
    for (unsigned twice = 0U; twice < 2U; ++twice) {
        CHECK(db_run(machine, 1U, &run) == DB_OK && run.stop == row->stop && run.retired == 0U);
        CHECK(memcmp(&before_machine, machine, sizeof(before_machine)) == 0);
        CHECK(memcmp(saved_ram, machine->scene_ram, sizeof(saved_ram)) == 0);
        CHECK(memcmp(saved_vram, machine->scene_vram, sizeof(saved_vram)) == 0);
        CHECK(memcmp(saved_sound, machine->scene_sound_ram, sizeof(saved_sound)) == 0);
        ++atomic_checks;
    }
    return 0;
}

static int group_atomic(void) {
    db_machine *machine = NULL;
    CHECK(db_create(DB_VIDEO_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < sizeof(probe_rows) / sizeof(probe_rows[0]); ++i) {
        const probe_row *row = &probe_rows[i];
        for (unsigned variant = 0U; variant < 4U; ++variant) {
            const unsigned running = variant & 1U;
            const unsigned flight = variant >> 1U;
            if (running != 0U && (row->stop_step != 0 || row->mode != PROBE_CLOCKED)) continue; /* the running start is only a first-access refusal after the clock store */
            if (atomic_case(machine, row, running, flight) != 0) {
                (void)fprintf(stderr, "atomic row %s running=%u flight=%u\n", row->id, running, flight);
                return 1;
            }
        }
    }
    db_destroy(machine);
    return 0;
}

/* ---- hidden ---- */
static int hidden_equal(const db_machine *a, const db_machine *b) {
    return memcmp(a->state.gpr, b->state.gpr, sizeof(a->state.gpr)) == 0 && a->state.pc == b->state.pc &&
        a->state.retired == b->state.retired && a->state.pending_branch == b->state.pending_branch &&
        a->state.branch_target == b->state.branch_target && a->state.t == b->state.t && a->sr == b->sr &&
        a->ssr == b->ssr && a->spc == b->spc && a->sgr == b->sgr && a->vbr == b->vbr && a->expevt == b->expevt &&
        a->intevt == b->intevt && a->tra == b->tra && memcmp(a->bank, b->bank, sizeof(a->bank)) == 0 &&
        a->tmu_str0 == b->tmu_str0 && a->tmu_tcor == b->tmu_tcor && a->tmu_tcnt == b->tmu_tcnt &&
        a->tmu_tcr == b->tmu_tcr && a->tmu_ipra == b->tmu_ipra && a->tmu_armed == b->tmu_armed &&
        a->tmu_anchor == b->tmu_anchor && a->tmu_event == b->tmu_event && a->tmu_wake == b->tmu_wake &&
        a->holly.ist == b->holly.ist && memcmp(a->holly.iml, b->holly.iml, sizeof(a->holly.iml)) == 0 &&
        a->holly.vint == b->holly.vint && a->holly.load == b->holly.load && a->holly.running == b->holly.running &&
        a->holly.anchor == b->holly.anchor && a->holly.pix[0] == b->holly.pix[0] && a->holly.pix[1] == b->holly.pix[1] &&
        a->holly.frame == b->holly.frame && a->holly.wake == b->holly.wake &&
        memcmp(ram_bytes_const(a) + 0x10000, ram_bytes_const(b) + 0x10000, 0x20000U) == 0;
}

static int hidden_load(db_machine *machine) {
    probe_patch patches[4];
    patches[0].index = PROBE_COIN_IPRA; patches[0].value = UINT32_C(0x8000); patches[0].wide = 0;
    patches[1].index = PROBE_COIN_TCNT; patches[1].value = 1249U; patches[1].wide = 1; /* due 16 * 1250 after the start, about 20,000 retired */
    patches[2].index = PROBE_COIN_IML; patches[2].value = 8U; patches[2].wide = 0;
    patches[3].index = PROBE_COIN_TSTR; patches[3].value = 1U; patches[3].wide = 0;
    return probe_load(machine, suite_probe_coin_words, PROBE_COIN_WORDS, suite_probe_coin_handler_words,
                      sizeof(suite_probe_coin_handler_words) / sizeof(suite_probe_coin_handler_words[0]), patches, 4U, 1);
}

static uint8_t mark[PROBE_TOTAL + 1U];

static int group_hidden(void) {
    db_machine *stepper = NULL;
    db_machine *whole = NULL;
    db_machine *split = NULL;
    db_run_result run;
    uint64_t centers[64];
    size_t center_count = 0U;
    uint32_t last_ist = 0U;
    uint32_t last_tcr = 0U;
    uint32_t last_intevt = 0U;
    int last_inside = 0;
    CHECK(db_create(DB_VIDEO_PROFILE_ID, &stepper) == DB_OK && db_create(DB_VIDEO_PROFILE_ID, &whole) == DB_OK && db_create(DB_VIDEO_PROFILE_ID, &split) == DB_OK);
    CHECK(hidden_load(stepper) && hidden_load(whole));
    while (stepper->state.retired < PROBE_TOTAL) {
        const int inside = stepper->state.pc >= PROBE_VECTOR && stepper->state.pc < PROBE_VECTOR + UINT32_C(0x100);
        if (stepper->holly.ist != last_ist || (stepper->tmu_tcr & DB_TCR_UNF) != (last_tcr & DB_TCR_UNF) ||
            stepper->intevt != last_intevt || inside != last_inside) {
            CHECK(center_count < 64U);
            centers[center_count++] = stepper->state.retired;
            last_ist = stepper->holly.ist;
            last_tcr = stepper->tmu_tcr;
            last_intevt = stepper->intevt;
            last_inside = inside;
        }
        CHECK(db_run(stepper, 1U, &run) == DB_OK && run.retired == 1U);
    }
    CHECK(probe_run_to(whole, PROBE_TOTAL) == 0);
    CHECK(hidden_equal(whole, stepper));
    /* The public header indexes the Holly counter IML6 at 0, IML4 at 1 and IML2 at 2. The coin
     * guest raises only the IML6 NRM level, so the level-6 entries must land in index 0 and the
     * other two indexes must stay zero. */
    CHECK(whole->counters.interrupts[0] > 0U);
    CHECK(whole->counters.interrupts[1] == 0U && whole->counters.interrupts[2] == 0U);
    CHECK(center_count >= 6U); /* two entries, their returns and the status changes of both sources */
    mark[0] = 1U;
    mark[PROBE_TOTAL] = 1U;
    for (size_t c = 0U; c < center_count; ++c)
        for (int64_t d = -3; d <= 3; ++d) {
            const int64_t k = (int64_t)centers[c] + d;
            if (k >= 0 && k <= (int64_t)PROBE_TOTAL) mark[k] = 1U;
        }
    for (uint64_t k = 0U; k <= PROBE_TOTAL; ++k) {
        if (mark[k] == 0U) continue;
        CHECK(hidden_load(split));
        CHECK(probe_run_to(split, k) == 0 && probe_run_to(split, PROBE_TOTAL) == 0);
        CHECK(hidden_equal(split, whole));
        ++hidden_splits;
    }
    db_destroy(stepper);
    db_destroy(whole);
    db_destroy(split);
    return 0;
}

/* ---- reset ---- */
static int fields_reset(const db_machine *m) {
    return m->holly.ist == 0U && m->holly.iml[0] == 0U && m->holly.iml[1] == 0U && m->holly.iml[2] == 0U && m->holly.vint == 0U &&
        m->holly.load == 0U && m->holly.running == 0U && m->holly.anchor == 0U && m->holly.pix[0] == 0U && m->holly.pix[1] == 0U &&
        m->holly.frame == 0U && m->holly.wake == UINT64_MAX && m->tmu_tcor == UINT32_MAX && m->tmu_tcnt == UINT32_MAX &&
        m->tmu_str0 == 0U && m->tmu_tcr == 0U && m->tmu_ipra == 0U && m->tmu_armed == 0U && m->tmu_anchor == 0U &&
        m->tmu_event == 0U && m->tmu_wake == UINT64_MAX;
}

static void scribble(db_machine *m) {
    m->holly.ist = 0x18U; m->holly.iml[0] = 0x10U; m->holly.iml[1] = 0x10U; m->holly.iml[2] = 0x8U; m->holly.vint = 0x00150104U;
    m->holly.load = 0x020C0359U; m->holly.running = 1U; m->holly.anchor = 7U; m->holly.pix[0] = 9U; m->holly.pix[1] = 11U;
    m->holly.frame = 13U; m->holly.wake = 5U; m->tmu_tcor = 3U; m->tmu_tcnt = 4U; m->tmu_str0 = 1U; m->tmu_tcr = 0x21U;
    m->tmu_ipra = 0x8000U; m->tmu_armed = 1U; m->tmu_anchor = 6U; m->tmu_event = 80U; m->tmu_wake = 80U;
}

static int group_reset(void) {
    db_machine *machine = NULL;
    db_machine *other = NULL;
    CHECK(db_create(DB_VIDEO_PROFILE_ID, &machine) == DB_OK && db_create(DB_VIDEO_PROFILE_ID, &other) == DB_OK);
    CHECK(hidden_load(machine) && hidden_load(other));
    CHECK(fields_reset(machine) && fields_reset(other));
    scribble(machine);
    CHECK(!fields_reset(machine) && fields_reset(other)); /* the scribble is a real change and touches one instance only */
    CHECK(db_reset(machine) == DB_OK && fields_reset(machine));
    scribble(machine);
    CHECK(hidden_load(machine) && fields_reset(machine));
    CHECK(probe_run_to(machine, 5000U) == 0 && machine->tmu_str0 == 1U); /* the guest started the timer */
    CHECK(db_reset(machine) == DB_OK && fields_reset(machine));
    db_destroy(machine);
    db_destroy(other);
    return 0;
}

/* ---- static ---- */
/* Counts the file-scope declarations of a C text that are variables without const: comments, strings and preprocessor lines are
 * skipped, bodies of functions and initializers are skipped, and a declaration ends at its semicolon at depth zero. */
static unsigned scan_mutable_statics(const char *text, size_t length) {
    char head[512];
    size_t used = 0U;
    unsigned depth = 0U;
    unsigned violations = 0U;
    int has_initializer_body = 0;
    for (size_t i = 0U; i < length; ++i) {
        const char c = text[i];
        if (c == '/' && i + 1U < length && text[i + 1U] == '*') {
            i += 2U;
            while (i + 1U < length && !(text[i] == '*' && text[i + 1U] == '/')) ++i;
            ++i;
            continue;
        }
        if (c == '/' && i + 1U < length && text[i + 1U] == '/') {
            while (i < length && text[i] != '\n') ++i;
            continue;
        }
        if (c == '"' || c == '\'') {
            const char quote = c;
            ++i;
            while (i < length && text[i] != quote) i += text[i] == '\\' ? 2U : 1U;
            if (depth == 0U && used + 2U < sizeof(head)) head[used++] = 'S';
            continue;
        }
        if (c == '#' && depth == 0U && used == 0U) {
            while (i < length && !(text[i] == '\n' && (i == 0U || text[i - 1U] != '\\'))) ++i;
            continue;
        }
        if (c == '{') {
            if (depth == 0U && used + 2U < sizeof(head)) {
                head[used++] = '{';
                has_initializer_body = 0;
                for (size_t k = 0U; k < used; ++k) if (head[k] == '=') has_initializer_body = 1;
            }
            ++depth;
            continue;
        }
        if (c == '}') {
            if (depth > 0U) --depth;
            if (depth == 0U) {
                head[used] = '\0';
                if (!has_initializer_body && strchr(head, '(') != NULL) used = 0U; /* a function body ends the declaration */
            }
            continue;
        }
        if (depth > 0U) continue;
        if (c == ';') {
            head[used] = '\0';
            if (used > 0U && strstr(head, "typedef") == NULL && strchr(head, '(') == NULL && strstr(head, "const") == NULL) ++violations;
            else if (used > 0U && strstr(head, "typedef") == NULL && strchr(head, '=') != NULL && strstr(head, "const") == NULL) ++violations;
            used = 0U;
            continue;
        }
        if (used + 2U < sizeof(head) && !(used == 0U && (c == ' ' || c == '\n' || c == '\t' || c == '\r'))) head[used++] = c;
    }
    return violations;
}

static int read_source(const char *name, char **text, size_t *length) {
    char path[512];
    FILE *file;
    size_t got;
    (void)snprintf(path, sizeof(path), "%s/%s", DB_PROBE_SOURCE_DIR, name);
    file = fopen(path, "rb");
    CHECK(file != NULL);
    *text = malloc(262145U);
    CHECK(*text != NULL);
    got = fread(*text, 1U, 262144U, file);
    (void)fclose(file);
    CHECK(got > 0U && got < 262144U);
    (*text)[got] = '\0';
    *length = got;
    return 0;
}

static int group_static(void) {
    static const char planted[] = "static const uint32_t table[2] = {1U, 2U};\nstatic int f(void) { static int hidden; return hidden; }\nstatic uint64_t shared_counter;\n";
    static const char planted_initializer[] = "static uint32_t table[2] = {1U, 2U};\n";
    static const char clean[] = "static const uint32_t table[2] = {1U, 2U};\nstatic int f(int x) { return x + 1; }\nint g(void);\n";
    static const char *const names[2] = {"db_holly.c", "dreamblast.c"};
    for (size_t i = 0U; i < 2U; ++i) {
        char *text = NULL;
        size_t length = 0U;
        CHECK(read_source(names[i], &text, &length) == 0);
        CHECK(scan_mutable_statics(text, length) == 0U);
        free(text);
    }
    CHECK(scan_mutable_statics(clean, sizeof(clean) - 1U) == 0U);
    CHECK(scan_mutable_statics(planted, sizeof(planted) - 1U) == 1U);
    CHECK(scan_mutable_statics(planted_initializer, sizeof(planted_initializer) - 1U) == 1U);
    (void)printf("CONTROL planted-mutable-static refused\n");
    return 0;
}

typedef struct probe_group {
    const char *name;
    int (*run)(void);
} probe_group;

static const probe_group groups[] = {
    {"atomic", group_atomic},
    {"hidden", group_hidden},
    {"reset", group_reset},
    {"static", group_static},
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
        (void)printf("PASS: holly_state_probe atomic=%u hidden-splits=%u reset=pass static=pass\n", atomic_checks, hidden_splits);
    else
        (void)printf("PASS: holly_state_probe group %s\n", only);
    return 0;
}
