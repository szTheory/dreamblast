/* Original local-only freestanding C guest for the video profile. No assets or target runtime. The
 * direct-load profile supplies zeroed RAM and the stack; this is not firmware boot. The main program
 * programs the display control word with bit 23 set, the declared display schedule, the level-6 mask,
 * the vector base and timer 0, writes a marker straight after the timer start and then spins. The
 * picture advances one frame count per level-6 interrupt, inside the handler: an 8-tile binary bar of
 * the frame count, green for a set bit and red for a clear bit.
 */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define WORD(address) (*(volatile u32 *)(address))
#define HALF(address) (*(volatile u16 *)(address))
#define BYTE(address) (*(volatile u8 *)(address))

#define COUNT 0x8c030000U  /* completed handler count, written after the pixels */
#define MARKER 0x8c030004U /* written straight after the timer start store */
#define SLOT_PTR 0x8c030008U /* address of the slot the next frame fills */
#define PAINT 0x8c030090U  /* eight halfwords: the colour of each tile for the frame being drawn */
#define ROWS 0x8c03000cU    /* rows of the bar still to draw, kept in memory to spare registers */
#define SLOTS 0x8c030010U  /* per frame: the timer counter then the interrupt event code */
#define SLOT_SPAN 0x7fU    /* sixteen slots of two words: eight bytes each, 128 bytes */

#define BAR_Y 104U         /* first pixel row of the bar */
#define BAR_X 32U          /* first pixel column of the bar */
#define TILE_W 32U
#define TILE_H 32U
#define TILE_COUNT 8U
#define FRAME_W 320U
#define GREEN 0x07e0U
#define RED 0xf800U

/* The status register value loaded to start interrupts: MD set, IMASK 0. A named data word
 * so a control can replace it in a copy of the image. */
const volatile u32 video_sr_word = 0x40000000U;

/* Level-6 handler. Only R0-R7 are used, which the entry bank exchange already made private, so no
 * register is saved. The frame count is read again rather than held, the row count lives in memory and
 * the colours of the eight tiles are staged in a small table, all to stay inside those registers; delayed
 * true-branches are switched off because the video profile does not decode them. The timer counter and the event code are read first. */
__attribute__((interrupt_handler, nosave_low_regs, used, optimize("no-delayed-branch")))
void video_handler(void)
{
    const u32 timer = WORD(0xffd8000cU);
    const u32 event = WORD(0xff000028U);
    const u32 where = WORD(SLOT_PTR);
    volatile u32 *slot = (volatile u32 *)where;
    slot[0] = timer;
    slot[1] = event;
    WORD(SLOT_PTR) = SLOTS + ((where + 8U - SLOTS) & SLOT_SPAN); /* the next slot, wrapping after sixteen */
    WORD(0xa05f6900U) = 8U; /* clear the vblank-in bit */
    const u32 next = WORD(COUNT) + 1U;
    volatile u16 *paint = (volatile u16 *)PAINT; /* one colour per tile, chosen from the bits of the new count */
    unsigned mask = 1U;
    do {
        *paint++ = (next & mask) != 0U ? GREEN : RED;
        mask += mask;
    } while (mask != 0x100U);
    volatile u16 *pixel = (volatile u16 *)(0xa5000000U + 2U * (FRAME_W * BAR_Y + BAR_X));
    WORD(ROWS) = TILE_H;
    do {
        volatile u16 *tile = (volatile u16 *)PAINT;
        unsigned t = TILE_COUNT;
        do {
            unsigned x = TILE_W;
            do { *pixel++ = *tile; } while (--x != 0U);
            tile++;
        } while (--t != 0U);
        pixel += FRAME_W - TILE_COUNT * TILE_W; /* the next pixel row of the bar */
        WORD(ROWS) = WORD(ROWS) - 1U;
    } while (WORD(ROWS) != 0U);
    WORD(COUNT) = WORD(COUNT) + 1U; /* publish the completed frame count only after every pixel */
}

/* Vector table entry at the image start plus 0x600: load the handler address and jump. */
__asm__(".section .vector.interrupt,\"ax\",@progbits\n"
        ".global _video_vector\n"
        "_video_vector:\n"
        "\tmov.l 1f,r0\n"
        "\tjmp @r0\n"
        "\tnop\n"
        "\t.align 2\n"
        "1:\t.long _video_handler\n"
        "\t.text\n");

__attribute__((section(".text.entry"), used, noreturn))
void guest_entry(void)
{
    WORD(0xa05f8044U) = 0x00800005U; /* display control: enable, 16-bit format, bit 23 set */
    WORD(0xa05f8048U) = 9U;
    WORD(0xa05f8050U) = 0U;
    WORD(0xa05f805cU) = 0x0013bc9fU;
    WORD(COUNT) = 0U;
    WORD(MARKER) = 0U;
    WORD(SLOT_PTR) = SLOTS;
    WORD(0xa05f6930U) = 8U;          /* level-6 mask: vblank-in */
    WORD(0xa05f6900U) = 0x18U;       /* clear both stale status bits */
    WORD(0xa05f80ccU) = 0x00150104U; /* vblank-in on line 260, vblank-out on line 21 */
    WORD(0xa05f80d8U) = 0x020c0359U; /* 858 x 525 total, starts the schedule */
    __asm__ volatile("ldc %0,vbr" : : "r"(0x8c010000U));
    WORD(0xffd80008U) = 0xffffffffU; /* reload value */
    WORD(0xffd8000cU) = 0xffffffffU; /* counter */
    HALF(0xffd80010U) = 0U;          /* no underflow interrupt, count at a sixteenth of the clock */
    BYTE(0xffd80004U) = 1U;          /* start timer 0 */
    WORD(MARKER) = 1U;               /* timer-started marker */
    __asm__ volatile("ldc %0,sr" : : "r"(video_sr_word) : "memory");
    for (;;) {
    }
}
