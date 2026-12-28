/* Original Dreamblast freestanding C tracer, authored for local verification.
 * No third-party guest code/assets/runtime. Redistribution remains unselected.
 * The direct-load profile supplies zeroed RAM and R15; no firmware is used.
 */
typedef unsigned int u32;
typedef unsigned short u16;
#define WORD(address) (*(volatile u32 *)(address))

__attribute__((section(".text.entry"), used, noreturn))
void guest_entry(void)
{
    WORD(0xa05f8044U) = 5U;
    WORD(0xa05f8048U) = 9U;
    WORD(0xa05f8050U) = 0U;
    WORD(0xa05f805cU) = 0x0013bc9fU;
    WORD(0x8c700000U) = 0x80000001U;
    WORD(0x8c700004U) = 0x0c800000U;
    WORD(0x8c700008U) = 0x01002009U;
    WORD(0x8c70000cU) = 0x01000000U;
    WORD(0xa05f6c04U) = 0x0c700000U;
    WORD(0xa05f6c10U) = 0U;
    WORD(0xa05f6c14U) = 1U;
    WORD(0xa05f6c18U) = 1U;

    /* GETCOND returns active-low A in bit 2 of response word 2. */
    const u16 color = (WORD(0x8c800008U) & 4U) != 0U ? 0x07e0U : 0xf800U;
    volatile u16 *row = (volatile u16 *)0xa5000000U;
    unsigned int y = 16U;
    do {
        volatile u16 *pixel = row;
        unsigned int x = 16U;
        do {
            *pixel++ = color;
        } while (--x != 0U);
        row += 320U;
    } while (--y != 0U);
    WORD(0x8c030000U) = 0xc0170001U;
    for (;;) { /* Completion is observed from guest RAM, never a host pixel fill. */ }
}
