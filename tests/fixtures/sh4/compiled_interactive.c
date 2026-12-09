/* Original local-only freestanding C scene. No assets or target runtime.
 * The direct-load profile supplies zeroed RAM and the stack; not firmware boot.
 */
typedef unsigned int u32;
typedef unsigned short u16;
#define WORD(address) (*(volatile u32 *)(address))
__attribute__((section(".text.entry"), used, noreturn))
void guest_entry(void)
{
    WORD(0xa05f8044U)=5U;
    WORD(0xa05f8048U)=9U;
    WORD(0xa05f8050U)=0U;
    WORD(0xa05f805cU)=0x0013bc9fU;
    WORD(0x8c700000U)=0x80000001U;
    WORD(0x8c700004U)=0x0c800000U;
    WORD(0x8c700008U)=0x01002009U;
    WORD(0x8c70000cU)=0x01000000U;
    WORD(0xa05f6c04U)=0x0c700000U;
    WORD(0xa05f6c10U)=0U;
    WORD(0xa05f6c14U)=1U;
    unsigned poll=0U;
    for (;;) {
        WORD(0x8c030008U)=1U; /* in progress: no output may qualify yet */
        WORD(0xa05f6c18U)=1U;
        const u32 sampled=WORD(0x8c800008U);
        const u16 color=(sampled&4U)!=0U ? 0x07e0U : 0xf800U;
        volatile u16 *row=(volatile u16 *)0xa500a080U; /* (64,64) */
        unsigned y=16U;
        do {
            volatile u16 *pixel=row;
            unsigned x=16U;
            do { *pixel++=color; } while (--x!=0U);
            row+=320U;
        } while (--y!=0U);
        WORD(0x8c030004U)=sampled;
        WORD(0x8c030000U)=++poll;
        WORD(0x8c030008U)=0U; /* publish completed poll only after all pixels */
    }
}
