/* Original local-only freestanding C scene paced by the TMU0 underflow interrupt.
 * No assets or target runtime. The direct-load profile supplies zeroed RAM and the stack;
 * this is not firmware boot. The main program only polls the controller into a mailbox and
 * spins; the picture advances one tile per timer interrupt, inside the handler.
 */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define WORD(address) (*(volatile u32 *)(address))
#define HALF(address) (*(volatile u16 *)(address))
#define BYTE(address) (*(volatile u8 *)(address))

#define TICK 0x8c030000U    /* completed handler count, written after the pixels */
#define SAMPLED 0x8c030004U /* latest controller word, written by the main program */
#define BUSY 0x8c030008U    /* 1 while a handler runs, cleared last */

/* The status register value loaded to start interrupts: MD set, IMASK 0. A named data word
 * so a control can replace it in a copy of the image. */
const volatile u32 paced_sr_word = 0x40000000U;

/* Timer 0 underflow handler. Only R0-R7 are used, which the entry bank exchange already
 * made private, so no register is saved. */
__attribute__((interrupt_handler, nosave_low_regs, used))
void paced_handler(void)
{
    WORD(BUSY) = 1U;
    HALF(0xffd80010U) = 0x0020U; /* clear the underflow flag, keep the interrupt enable and /4 */
    const u32 tick = WORD(TICK);
    const u16 color = (WORD(SAMPLED) & 4U) != 0U ? 0x07e0U : 0xf800U;
    volatile u16 *row = (volatile u16 *)(0xa500a080U + 32U * (tick & 15U)); /* y 64, x 64 + 16 * tile */
    unsigned y = 16U;
    do {
        volatile u16 *pixel = row;
        unsigned x = 16U;
        do { *pixel++ = color; } while (--x != 0U);
        row += 320U;
    } while (--y != 0U);
    WORD(TICK) = tick + 1U;
    WORD(BUSY) = 0U; /* publish the completed tick only after every pixel */
}

/* Vector table entry at the image start plus 0x600: load the handler address and jump. */
__asm__(".section .vector.interrupt,\"ax\",@progbits\n"
        ".global _paced_vector\n"
        "_paced_vector:\n"
        "\tmov.l 1f,r0\n"
        "\tjmp @r0\n"
        "\tnop\n"
        "\t.align 2\n"
        "1:\t.long _paced_handler\n"
        "\t.text\n");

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
    WORD(TICK) = 0U;
    WORD(BUSY) = 0U;
    __asm__ volatile("ldc %0,vbr" : : "r"(0x8c010000U));
    HALF(0xffd00004U) = 0x8000U; /* interrupt priority: timer 0 at level 8 */
    WORD(0xffd80008U) = 0x100U;  /* reload value */
    WORD(0xffd8000cU) = 0x100U;  /* counter */
    HALF(0xffd80010U) = 0x0020U; /* underflow interrupt enable, count at a quarter of the clock */
    BYTE(0xffd80004U) = 1U;      /* start timer 0 */
    __asm__ volatile("ldc %0,sr" : : "r"(paced_sr_word) : "memory");
    for (;;) {
        WORD(0xa05f6c18U) = 1U;
        WORD(SAMPLED) = WORD(0x8c800008U);
    }
}
