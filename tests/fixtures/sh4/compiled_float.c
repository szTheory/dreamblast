/* Original Dreamblast freestanding C single-precision float guest, authored for local verification.
 * No third-party guest code/assets/runtime. Redistribution remains unselected.
 * The direct-load profile supplies zeroed RAM and R15; no firmware is used.
 *
 * It sets the floating-point status register explicitly (round to nearest, round toward zero, then round to nearest again)
 * with a plain LDS, computes add, subtract, multiply, divide, square root, fused multiply-add, integer conversion, truncation,
 * negate, absolute value, compare, constant loads and a transfer register round trip of operands read from volatile image data,
 * stores each result as a 32-bit word at 0x8c030010 onward (21 words), draws four tiles whose colour is a 16-bit halfword
 * of a stored result, then stores the completion word and spins.
 */
typedef unsigned int u32;
typedef unsigned short u16;
#define WORD(address) (*(volatile u32 *)(address))
#define FLOATWORD(address) (*(volatile float *)(address))
#define HALF(address) (*(volatile u16 *)(address))
/* The two status register values are defined once each: round to nearest and round toward zero (both with denormal flush). */
#define FPSCR_NEAREST_VALUE 0x00040000U
#define FPSCR_ZERO_VALUE 0x00040001U
/* Plain LDS Rm,FPSCR: the builtin merges with the old register through program-only integer forms. */
#define SET_FPSCR(value) __asm__ volatile("lds %0,fpscr" : : "r"(value) : "memory")
/* FLDS then FSTS: one float register through the transfer register to another (GCC emits neither by itself). */
#define ROUND_TRIP(out, in) __asm__ volatile("flds %1,fpul\n\tfsts fpul,%0" : "=f"(out) : "f"(in) : "fpul")
#define TILE(color, origin)                                              \
    do {                                                                 \
        volatile u16 *row = (volatile u16 *)(0xa5000000U + (origin));   \
        unsigned int y = 16U;                                            \
        do {                                                             \
            volatile u16 *pixel = row;                                   \
            unsigned int x = 16U;                                        \
            do {                                                         \
                *pixel++ = (color);                                      \
            } while (--x != 0U);                                         \
            row += 320U;                                                 \
        } while (--y != 0U);                                             \
    } while (0)

/* Operand table, indexed below: 0-1 add, 2-3 multiply, 4-5 divide, 6 square root, 7-9 fused multiply-add, 10-12 multiply then
 * add, 13 truncate, 14 negate, 15 absolute value, 16 round trip, 17-18 compare, 19 zero, 20 one. The integer for the conversion
 * is a separate word: a displacement load of an integer from the table is not a form the scene profile decodes. */
static const volatile u32 operands[21] = {
    0x3fdc167eU, 0x338427dfU, 0x3fe51c2cU, 0x3faa96f5U,
    0x4114b925U, 0x40e8d5c7U,
    0x3fc29912U,
    0x3fa1fb04U, 0x3f8991f1U, 0xbf99384dU,
    0x3fd53459U, 0x3fcde795U, 0xc030f1afU,
    0xc57615fdU,
    0x4000ead7U,
    0xc12b11e5U,
    0x3fb4a5f3U,
    0x41074b9cU, 0x407abf58U,
    0x00000000U, 0x3f800000U
};
static const volatile u32 integer_operand = 0x01000003U;

/* The five forms whose result depends on the rounding mode, stored at base: divide, square root, fused multiply-add, convert
 * from integer and the unfused multiply then add (the canary a contracting compiler would turn into the fused form). */
#define ROUNDED_FORMS(base)                                              \
    do {                                                                 \
        FLOATWORD((base)) = op[4] / op[5];                               \
        FLOATWORD((base) + 4U) = __builtin_sqrtf(op[6]);                 \
        FLOATWORD((base) + 8U) = __builtin_fmaf(op[7], op[8], op[9]);    \
        FLOATWORD((base) + 12U) = (float)(int)integer_operand;              \
        FLOATWORD((base) + 16U) = op[10] * op[11] + op[12];              \
    } while (0)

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

    const volatile float *const op = (const volatile float *)operands;
    SET_FPSCR(FPSCR_NEAREST_VALUE);
    FLOATWORD(0x8c030010U) = op[0] + op[1];
    FLOATWORD(0x8c030014U) = op[0] - op[1];
    FLOATWORD(0x8c030018U) = op[2] * op[3];
    SET_FPSCR(FPSCR_ZERO_VALUE);
    FLOATWORD(0x8c03001cU) = op[0] + op[1];
    FLOATWORD(0x8c030020U) = op[0] - op[1];
    FLOATWORD(0x8c030024U) = op[2] * op[3];
    ROUNDED_FORMS(0x8c030028U);
    SET_FPSCR(FPSCR_NEAREST_VALUE);
    ROUNDED_FORMS(0x8c03003cU);
    WORD(0x8c030050U) = (u32)(int)op[13];
    FLOATWORD(0x8c030054U) = -op[14];
    FLOATWORD(0x8c030058U) = __builtin_fabsf(op[15]);
    {
        const float x = op[17];
        const float y = op[18];
        const float zero = op[19];
        const float one = op[20];
        /* Each bit is added under a forward conditional branch: the status-flag-to-register transfer is not a form the scene
         * profile decodes, while the conditional branches are. The accumulator is the volatile result word itself. */
        WORD(0x8c03005cU) = 0U;
        if (x == x) { WORD(0x8c03005cU) += 1U; }
        if (x == y) { WORD(0x8c03005cU) += 2U; }
        if (x > y) { WORD(0x8c03005cU) += 4U; }
        if (y > x) { WORD(0x8c03005cU) += 8U; }
        if (zero == 0.0f) { WORD(0x8c03005cU) += 16U; }
        if (one == 1.0f) { WORD(0x8c03005cU) += 32U; }
    }
    {
        float copy;
        ROUND_TRIP(copy, op[16]);
        FLOATWORD(0x8c030060U) = copy;
    }

    const u16 color0 = HALF(0x8c030010U);
    const u16 color1 = HALF(0x8c030018U);
    const u16 color2 = HALF(0x8c03001cU);
    const u16 color3 = HALF(0x8c030024U);
    TILE(color0, 0U);
    TILE(color1, 32U);
    TILE(color2, 64U);
    TILE(color3, 96U);
    WORD(0x8c030000U) = 0xc0170001U;
    for (;;) { /* Completion is observed from guest RAM, never a host pixel fill. */ }
}
