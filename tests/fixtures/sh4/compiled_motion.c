/* Original local-only freestanding C motion card. No assets or target runtime.
 * The direct-load scene profile supplies zeroed RAM and the stack; not firmware
 * boot. Every loop value is a function local, so the linked image has no BSS.
 * The bar and the countdowns use pointer steps and decrement-and-test forms so
 * the compiled loop stays inside the scene profile's instruction set.
 */
typedef unsigned int u32;
typedef unsigned short u16;
#define WORD(address) (*(volatile u32 *)(address))
#define HALF(address) (*(volatile u16 *)(address))
#define VRAM 0xa5000000U

__attribute__((section(".text.entry"), used, noreturn))
void guest_entry(void)
{
    /* One admitted 320x240 RGB565 frame tuple. */
    WORD(0xa05f8044U) = 5U;
    WORD(0xa05f8048U) = 9U;
    WORD(0xa05f8050U) = 0U;
    WORD(0xa05f805cU) = 0x0013bc9fU;
    /* One Maple port-A GETCOND descriptor. */
    WORD(0x8c700000U) = 0x80000001U;
    WORD(0x8c700004U) = 0x0c800000U;
    WORD(0x8c700008U) = 0x01002009U;
    WORD(0x8c70000cU) = 0x01000000U;
    WORD(0xa05f6c04U) = 0x0c700000U;
    WORD(0xa05f6c10U) = 0U;
    WORD(0xa05f6c14U) = 1U;
    /* Draw the initial bar at x=0 before the loop so the first copied frame
     * always contains a bar. */
    {
        volatile u16 *pixel = (volatile u16 *)VRAM;
        unsigned y = 240U;
        do { *pixel = 0x07e0U; pixel += 320U; } while (--y != 0U);
    }
    volatile u16 *now = (volatile u16 *)VRAM;
    volatile u16 *old = (volatile u16 *)(VRAM + 299U * 2U);
    for (;;) {
        unsigned remaining = 300U;
        do {
            u32 sampled = 0U;
            u16 color = 0x07e0U;
            unsigned polls = 60U;
            do {
                WORD(0xa05f6c18U) = 1U;              /* start transfer */
                sampled = WORD(0x8c800008U);         /* buttons are active-low */
                color = (sampled & 4U) != 0U ? 0x07e0U : 0xf800U;
                HALF(VRAM + 239U * 640U + 319U * 2U) = 0x7e57U; /* marker */
                HALF(VRAM + 238U * 640U) = (u16)sampled;        /* button probe */
            } while (--polls != 0U);
            volatile u16 *erase = old;
            volatile u16 *draw = now;
            unsigned y = 240U;
            do { *erase = 0U; *draw = color; erase += 320U; draw += 320U; } while (--y != 0U);
            HALF(VRAM + 239U * 640U + 319U * 2U) = 0x7e57U; /* marker after the draw */
            HALF(VRAM + 238U * 640U) = (u16)sampled;        /* probe after the draw */
            old = now;
            now += 2U;
        } while (--remaining != 0U);
        now = (volatile u16 *)VRAM;
        old = (volatile u16 *)(VRAM + 299U * 2U);
    }
}
