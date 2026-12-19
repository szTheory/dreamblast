#include "db_internal.h"

/* Own binary32 arithmetic on 32-bit encodings: pure functions, no state, the rounding mode is an
 * argument and only integer operations are used. Layout: sign bit 31, biased exponent 30..23,
 * fraction 22..0. The SH-4 wrapper in db_cpu.c owns the FPSCR rules (flush, NaN screening, state). */

#define FPU_GUARD_BITS 32U

static unsigned top_bit(uint64_t value) {
    unsigned position = 0U;
    while (value > 1U) {
        value >>= 1U;
        ++position;
    }
    return position;
}

/* Shared tail of every rounded result: the value is wide * 2^scale (wide nonzero, a nonzero sticky means a further
 * nonzero amount below one unit of wide, which may only be given when wide has more than 24 significant bits). Flush
 * rule (the grid reading, decided from the manual's worked example, one example and no corpus separation): the value is
 * rounded to 24 significant bits, or on the denormal grid (multiples of 2^-149) when it lies below 2^-126, then a
 * result that is still denormal is flushed to a zero of its own sign. Rounding 0 is to nearest even, 1 toward zero;
 * the carry runs into the exponent through the packed addition, and a result at or above 2^128 is infinity to
 * nearest and the largest finite value toward zero. */
static uint32_t round_pack(uint32_t sign, int32_t scale, uint64_t wide, unsigned sticky, unsigned rounding) {
    const int32_t exponent = scale + (int32_t)top_bit(wide);
    const int32_t grid = exponent < -126 ? -126 : exponent;
    const int32_t drop = grid - 23 - scale;
    uint64_t significand = 0U;
    if (exponent > 127) return sign | (rounding == 0U ? UINT32_C(0x7f800000) : UINT32_C(0x7f7fffff));
    if (drop <= 0) {
        significand = wide << (unsigned)-drop;
    } else if (drop < 64) {
        const uint64_t remainder = wide & ((UINT64_C(1) << (unsigned)drop) - 1U);
        const uint64_t half = UINT64_C(1) << (unsigned)(drop - 1);
        significand = wide >> (unsigned)drop;
        if (rounding == 0U && (remainder > half || (remainder == half && (sticky != 0U || (significand & 1U) != 0U)))) ++significand;
    }
    const uint32_t bits = ((uint32_t)(grid + 126) << 23U) + (uint32_t)significand;
    if (bits >= UINT32_C(0x7f800000)) return sign | (rounding == 0U ? UINT32_C(0x7f800000) : UINT32_C(0x7f7fffff));
    return sign | (bits < UINT32_C(0x00800000) ? 0U : bits);
}

/* Sum of two operands. Preconditions (the wrapper provides them): no NaN and no denormal operand. Rounding 0
 * rounds to nearest even, 1 rounds toward zero. Zeros follow the signed-zero rule (two negative zeros give a
 * negative zero, every other zero sum is positive), infinities follow the usual rules (opposite infinities give
 * the canonical NaN), a sum at or above 2^128 is infinity when rounding to nearest and the largest finite value
 * when rounding toward zero, and a result below the smallest normal value is returned as a zero of its own sign
 * (a sum is exact on the denormal grid, so the flush rule of round_pack never rounds it). The exact sum is formed on a 56-bit scale with 32 guard bits; operands more than 55 binary places apart
 * contribute only a sticky bit, which cannot change a rounding decision made 32 places above it. */
uint32_t fpu_add(uint32_t a, uint32_t b, unsigned rounding) {
    if ((a & UINT32_C(0x7fffffff)) < (b & UINT32_C(0x7fffffff))) {
        const uint32_t swap = a;
        a = b;
        b = swap;
    }
    const uint32_t sign = a >> 31U;
    if ((a & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000))
        return (b & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000) && ((a ^ b) >> 31U) != 0U ? DB_FPU_CANONICAL_NAN : a;
    if ((b & UINT32_C(0x7fffffff)) == 0U) return (a & UINT32_C(0x7fffffff)) == 0U ? a & b : a;
    const uint32_t exponent_a = (a >> 23U) & UINT32_C(0xff);
    const uint32_t exponent_b = (b >> 23U) & UINT32_C(0xff);
    const uint64_t significand_a = (uint64_t)((a & UINT32_C(0x7fffff)) | UINT32_C(0x800000));
    const uint64_t significand_b = (uint64_t)((b & UINT32_C(0x7fffff)) | UINT32_C(0x800000));
    const uint32_t distance = exponent_a - exponent_b;
    const uint64_t wide_a = significand_a << FPU_GUARD_BITS;
    uint64_t wide_b = significand_b << FPU_GUARD_BITS;
    if (distance >= 56U) {
        wide_b = 1U;
    } else if (distance != 0U) {
        const uint64_t lost = wide_b & ((UINT64_C(1) << distance) - 1U);
        wide_b = (wide_b >> distance) | (lost != 0U ? 1U : 0U);
    }
    const uint64_t sum = ((a ^ b) >> 31U) != 0U ? wide_a - wide_b : wide_a + wide_b;
    if (sum == 0U) return 0U;
    return round_pack(sign << 31U, (int32_t)exponent_a - 182, sum, 0U, rounding);
}

/* Product of two operands. Preconditions (the wrapper provides them): no NaN and no denormal operand. Zero times
 * infinity gives the canonical NaN, an infinity or zero operand otherwise gives an infinity or a zero with the
 * exclusive-or of the signs. The exact 48-bit significand product is rounded to 24 bits like a sum (rounding 0 to
 * nearest even, 1 toward zero); a result at or above 2^128 is infinity to nearest and the largest finite value toward
 * zero, and a result below the smallest normal value follows the flush rule of round_pack. */
uint32_t fpu_mul(uint32_t a, uint32_t b, unsigned rounding) {
    const uint32_t sign = (a ^ b) & UINT32_C(0x80000000);
    const int zero = (a & UINT32_C(0x7fffffff)) == 0U || (b & UINT32_C(0x7fffffff)) == 0U;
    const int infinite = (a & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000) || (b & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000);
    if (infinite) return zero ? DB_FPU_CANONICAL_NAN : sign | UINT32_C(0x7f800000);
    if (zero) return sign;
    const uint64_t product = (uint64_t)((a & UINT32_C(0x7fffff)) | UINT32_C(0x800000)) * ((b & UINT32_C(0x7fffff)) | UINT32_C(0x800000));
    return round_pack(sign, (int32_t)((a >> 23U) & UINT32_C(0xff)) + (int32_t)((b >> 23U) & UINT32_C(0xff)) - 300, product, 0U, rounding);
}

/* Multiply-add a * b + c, the three operands and one rounding (FMAC). Preconditions (the wrapper provides them): no NaN
 * and no denormal operand. Infinity times zero and opposite infinities give the canonical NaN, an infinity otherwise
 * propagates, and a zero product leaves the addend (two negative zeros stay negative, every other zero is positive).
 * Otherwise the 48-bit product and the 24-bit addend are placed with their top bits at bit 60 of a 64-bit word, so
 * nothing is lost for any gap up to 13 places and the smaller operand's lost bits are a sticky indicator beyond that
 * (a subtraction takes one unit off the word, which the sticky indicator restores in round_pack). The larger magnitude
 * keeps its sign, an exact cancellation gives +0, and round_pack is the only rounding. */
uint32_t fpu_fmac(uint32_t a, uint32_t b, uint32_t c, unsigned rounding) {
    const uint32_t sign = (a ^ b) & UINT32_C(0x80000000);
    const int zero = (a & UINT32_C(0x7fffffff)) == 0U || (b & UINT32_C(0x7fffffff)) == 0U;
    const int infinite = (a & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000) || (b & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000);
    const int c_infinite = (c & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000);
    if (infinite) return zero || (c_infinite && ((c ^ sign) >> 31U) != 0U) ? DB_FPU_CANONICAL_NAN : sign | UINT32_C(0x7f800000);
    if (c_infinite) return c;
    if (zero) return (c & UINT32_C(0x7fffffff)) == 0U ? sign & c : c;
    const uint64_t product = (uint64_t)((a & UINT32_C(0x7fffff)) | UINT32_C(0x800000)) * ((b & UINT32_C(0x7fffff)) | UINT32_C(0x800000));
    const int32_t scale = (int32_t)((a >> 23U) & UINT32_C(0xff)) + (int32_t)((b >> 23U) & UINT32_C(0xff)) - 300;
    if ((c & UINT32_C(0x7fffffff)) == 0U) return round_pack(sign, scale, product, 0U, rounding);
    const unsigned top = top_bit(product);
    uint64_t x = product << (60U - top), y = (uint64_t)((c & UINT32_C(0x7fffff)) | UINT32_C(0x800000)) << 37U;
    uint32_t x_sign = sign, y_sign = c & UINT32_C(0x80000000);
    int32_t exponent = scale + (int32_t)top, gap = exponent - ((int32_t)((c >> 23U) & UINT32_C(0xff)) - 127);
    unsigned sticky = 0U;
    if (gap < 0 || (gap == 0 && y > x)) {
        const uint64_t swap_value = x;
        const uint32_t swap_sign = x_sign;
        exponent -= gap;
        gap = -gap;
        x = y;
        y = swap_value;
        x_sign = y_sign;
        y_sign = swap_sign;
    }
    if (gap >= 64) {
        sticky = 1U;
        y = 0U;
    } else if (gap > 0) {
        sticky = (y & ((UINT64_C(1) << (unsigned)gap) - 1U)) != 0U ? 1U : 0U;
        y >>= (unsigned)gap;
    }
    x = x_sign == y_sign ? x + y : x - y - sticky;
    return x == 0U ? 0U : round_pack(x_sign, exponent - 60, x, sticky, rounding);
}

/* Quotient a / b. Preconditions (the wrapper provides them): no NaN and no denormal operand. Infinity over infinity and
 * zero over zero give the canonical NaN, a nonzero value over zero gives an infinity, a finite value over an infinity
 * gives a zero, and the sign is the exclusive-or of the operand signs. Otherwise the significands are divided as
 * integers: 32 quotient bits (at least 32 and below 34 significant bits) plus the exact remainder as the sticky
 * indicator, so the one rounding of round_pack is the only rounding. */
uint32_t fpu_div(uint32_t a, uint32_t b, unsigned rounding) {
    const uint32_t sign = (a ^ b) & UINT32_C(0x80000000);
    const int a_infinite = (a & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000);
    const int b_infinite = (b & UINT32_C(0x7fffffff)) == UINT32_C(0x7f800000);
    const int a_zero = (a & UINT32_C(0x7fffffff)) == 0U;
    const int b_zero = (b & UINT32_C(0x7fffffff)) == 0U;
    if ((a_infinite && b_infinite) || (a_zero && b_zero)) return DB_FPU_CANONICAL_NAN;
    if (a_infinite || b_zero) return sign | UINT32_C(0x7f800000);
    if (b_infinite || a_zero) return sign;
    const uint64_t dividend = (uint64_t)((a & UINT32_C(0x7fffff)) | UINT32_C(0x800000)) << 32U;
    const uint64_t divisor = (uint64_t)((b & UINT32_C(0x7fffff)) | UINT32_C(0x800000));
    return round_pack(sign, (int32_t)((a >> 23U) & UINT32_C(0xff)) - (int32_t)((b >> 23U) & UINT32_C(0xff)) - 32,
                      dividend / divisor, dividend % divisor != 0U ? 1U : 0U, rounding);
}

/* Square root. Preconditions (the wrapper provides them): no NaN and no denormal operand. A zero gives itself (so
 * negative zero stays negative), a negative nonzero value (negative infinity included) gives the canonical NaN, positive
 * infinity gives itself. Otherwise the significand, made an even power of two by one more bit when the exponent is odd,
 * is scaled by 2^38 and its integer root (a bounded bitwise loop of 32 steps, 31 to 32 bits) is rounded once, with
 * sticky set when the root is not exact. */
uint32_t fpu_sqrt(uint32_t a, unsigned rounding) {
    if ((a & UINT32_C(0x7fffffff)) == 0U || a == UINT32_C(0x7f800000)) return a;
    if ((a >> 31U) != 0U) return DB_FPU_CANONICAL_NAN;
    int32_t exponent = (int32_t)((a >> 23U) & UINT32_C(0xff)) - 150;
    uint64_t radicand = (uint64_t)((a & UINT32_C(0x7fffff)) | UINT32_C(0x800000));
    uint64_t root = 0U, remaining, bit = UINT64_C(1) << 62U;
    if ((exponent & 1) != 0) {
        radicand <<= 1U;
        --exponent;
    }
    remaining = radicand << 38U;
    while (bit > remaining) bit >>= 2U;
    while (bit != 0U) {
        if (remaining >= root + bit) {
            remaining -= root + bit;
            root = (root >> 1U) + bit;
        } else {
            root >>= 1U;
        }
        bit >>= 2U;
    }
    return round_pack(0U, exponent / 2 - 19, root, remaining != 0U ? 1U : 0U, rounding);
}

/* Signed 32-bit integer (the two's-complement pattern in value) to binary32, rounded to 24 significant bits like a sum
 * or a product (rounding 0 to nearest even, 1 toward zero) with the carry into the exponent. Zero gives +0; no NaN,
 * infinity or denormal result is possible. The magnitude is taken with an unsigned negate, so the most negative
 * value is exact. */
uint32_t fpu_from_int(uint32_t value, unsigned rounding) {
    const uint32_t sign = value & UINT32_C(0x80000000);
    const uint64_t magnitude = sign != 0U ? (uint64_t)(UINT32_C(0) - value) : (uint64_t)value;
    if (magnitude == 0U) return 0U;
    return round_pack(sign, 0, magnitude, 0U, rounding);
}

/* Binary32 to signed 32-bit integer, truncating toward zero whatever the rounding mode. A NaN gives H'80000000; a
 * magnitude below one (zero, denormal) gives 0; a magnitude of 2^31 or more (both infinities included) saturates to
 * H'7FFFFFFF or H'80000000 by sign. The wrapper has already flushed a denormal operand. */
uint32_t fpu_trunc(uint32_t bits) {
    const uint32_t exponent = (bits >> 23U) & UINT32_C(0xff);
    const uint32_t significand = (bits & UINT32_C(0x7fffff)) | UINT32_C(0x800000);
    uint32_t magnitude;
    if (exponent == 255U && (bits & UINT32_C(0x7fffff)) != 0U) return UINT32_C(0x80000000);
    if (exponent < 127U) return 0U;
    if (exponent >= 158U) return (bits >> 31U) != 0U ? UINT32_C(0x80000000) : UINT32_C(0x7fffffff);
    magnitude = exponent >= 150U ? significand << (exponent - 150U) : significand >> (150U - exponent);
    return (bits >> 31U) != 0U ? UINT32_C(0) - magnitude : magnitude;
}
