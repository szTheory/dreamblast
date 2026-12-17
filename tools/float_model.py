#!/usr/bin/env python3
"""Independent exact-rational reference for SH-4 single-precision arithmetic.

The model is a checking reference, never a source of results for the core to copy. It uses only
integers and fractions.Fraction (plus math.isqrt for the square root): no host float, no fused host
operation. Encodings are packed and unpacked with integer shifts and masks. It covers add, subtract,
multiply, divide, square root, multiply-accumulate (one rounding), integer conversion both ways,
comparisons and the sign-bit forms, for round to nearest even (mode 0) and round toward zero (mode 1)
with denormal flush (DN=1) and the SH-4 NaN encoding, the FPSCR write mask and refusal predicate, and
the FR/XF bank view."""
from fractions import Fraction
from math import isqrt

CANONICAL_NAN = 0x7FBFFFFF
POSITIVE_INFINITY = 0x7F800000
SIGN = 0x80000000
MAX_FINITE = 0x7F7FFFFF
FPSCR_RESET = 0x00040001
FPSCR_MASK = 0x003FFFFF
FPSCR_FR = 1 << 21
FPSCR_SZ = 1 << 20
FPSCR_PR = 1 << 19
FPSCR_DN = 1 << 18
FPSCR_ENABLE = 0x0F80
FLUSH_VARIANTS = ('after', 'before', 'grid')
FLDI0 = 0x00000000
FLDI1 = 0x3F800000


def pow2(exponent):
    return Fraction(1 << exponent) if exponent >= 0 else Fraction(1, 1 << -exponent)


MIN_NORMAL = pow2(-126)
OVERFLOW_EDGE = pow2(128)


def fields(bits):
    return (bits >> 31) & 1, (bits >> 23) & 0xFF, bits & 0x7FFFFF


def classify(bits):
    """zero, denormal, normal, infinity, qnan or snan. On the SH-4 a NaN whose fraction MSB is 1 is signalling."""
    sign, exponent, fraction = fields(bits)
    if exponent == 0xFF:
        if fraction == 0:
            return 'infinity'
        return 'snan' if fraction & 0x400000 else 'qnan'
    if exponent == 0:
        return 'zero' if fraction == 0 else 'denormal'
    return 'normal'


def exact(bits):
    """Exact signed value of a finite encoding as a Fraction (a zero loses its sign here)."""
    sign, exponent, fraction = fields(bits)
    if exponent == 0xFF:
        raise ValueError('not finite')
    if exponent == 0:
        magnitude = Fraction(fraction) * pow2(-149)
    else:
        magnitude = Fraction(0x800000 | fraction) * pow2(exponent - 150)
    return -magnitude if sign else magnitude


def _floor_log2(magnitude):
    exponent = magnitude.numerator.bit_length() - magnitude.denominator.bit_length()
    if pow2(exponent) > magnitude:
        exponent -= 1
    return exponent


def _round_units(magnitude, quantum_exponent, mode):
    scaled = magnitude / pow2(quantum_exponent)
    whole, remainder = divmod(scaled.numerator, scaled.denominator)
    if mode == 1 or remainder == 0:
        return whole
    twice = 2 * remainder
    if twice > scaled.denominator or (twice == scaled.denominator and whole & 1):
        return whole + 1
    return whole


def round_pack(value, mode, sign_of_zero=0, flush='after'):
    """Round an exact Fraction to a binary32 encoding with DN=1.

    How a result below the minimum normal is flushed is undecided: the recorded vector results do not separate the
    variants and the manual passages on denormals and underflow do not fix the order. Flush after rounding is the
    default; the others are kept for comparison.
    after: round to 24 significant bits with an unbounded exponent, then flush a result below the minimum normal to
    zero (an exact value that rounds up to the minimum normal stays normal).
    before: flush any exact value below the minimum normal to zero without rounding.
    grid: below the minimum normal round on the denormal grid (a multiple of 2^-149), then flush a result that is
    still denormal; a value that rounds up to the minimum normal stays normal. This is the reading that matches the
    worked multiply example of the manual's underflow notice (section 6.7.1)."""
    if mode not in (0, 1):
        raise ValueError('rounding mode must be 0 or 1')
    if flush not in FLUSH_VARIANTS:
        raise ValueError('flush variant must be after, before or grid')
    if value == 0:
        return sign_of_zero << 31
    sign = 1 if value < 0 else 0
    magnitude = abs(value)
    if flush == 'before' and magnitude < MIN_NORMAL:
        return sign << 31
    if flush == 'grid' and magnitude < MIN_NORMAL:
        up = _round_units(magnitude, -149, mode) * pow2(-149) >= MIN_NORMAL
        return (sign << 31) | (0x00800000 if up else 0)
    exponent = _floor_log2(magnitude)
    units = _round_units(magnitude, exponent - 23, mode)
    rounded = Fraction(units) * pow2(exponent - 23)
    if rounded < MIN_NORMAL:
        return sign << 31
    if rounded >= OVERFLOW_EDGE:
        return (sign << 31) | (POSITIVE_INFINITY if mode == 0 else MAX_FINITE)
    exponent = _floor_log2(rounded)
    significand = int(rounded / pow2(exponent - 23))
    assert 0x800000 <= significand <= 0xFFFFFF
    return (sign << 31) | ((exponent + 127) << 23) | (significand - 0x800000)


def _is_nan(bits):
    return classify(bits) in ('snan', 'qnan')


def _flushed(bits):
    """Signed exact value with a denormal treated as a zero of the same sign, and the sign bit."""
    kind = classify(bits)
    sign = bits >> 31
    if kind in ('zero', 'denormal'):
        return Fraction(0), sign
    return exact(bits), sign


def add(a, b, mode, flush='after'):
    if _is_nan(a) or _is_nan(b):
        return CANONICAL_NAN
    a_inf, b_inf = classify(a) == 'infinity', classify(b) == 'infinity'
    if a_inf and b_inf:
        return CANONICAL_NAN if (a ^ b) & SIGN else a
    if a_inf:
        return a
    if b_inf:
        return b
    value_a, sign_a = _flushed(a)
    value_b, sign_b = _flushed(b)
    total = value_a + value_b
    if total == 0:
        both_zero = value_a == 0 and value_b == 0
        return round_pack(total, mode, (sign_a & sign_b) if both_zero else 0, flush)
    return round_pack(total, mode, 0, flush)


def sub(a, b, mode, flush='after'):
    """FSUB is add with the sign bit of b flipped, except that a NaN b is left alone."""
    return add(a, b if _is_nan(b) else b ^ SIGN, mode, flush)


def mul(a, b, mode, flush='after'):
    if _is_nan(a) or _is_nan(b):
        return CANONICAL_NAN
    zero_a = classify(a) in ('zero', 'denormal')
    zero_b = classify(b) in ('zero', 'denormal')
    inf_a, inf_b = classify(a) == 'infinity', classify(b) == 'infinity'
    if (inf_a and zero_b) or (inf_b and zero_a):
        return CANONICAL_NAN
    sign = ((a ^ b) >> 31) & 1
    if inf_a or inf_b:
        return (sign << 31) | POSITIVE_INFINITY
    value_a, _ = _flushed(a)
    value_b, _ = _flushed(b)
    return round_pack(value_a * value_b, mode, sign, flush)


def _is_inf(bits):
    return classify(bits) == 'infinity'


def _is_zero(bits):
    """A zero or, under DN=1, a denormal."""
    return classify(bits) in ('zero', 'denormal')


def div(a, b, mode, flush='after'):
    """FDIV: FRn / FRm with a = FRn and b = FRm (manual 9.30)."""
    if _is_nan(a) or _is_nan(b):
        return CANONICAL_NAN
    sign = ((a ^ b) >> 31) & 1
    zero_a, zero_b = _is_zero(a), _is_zero(b)
    inf_a, inf_b = _is_inf(a), _is_inf(b)
    if (zero_a and zero_b) or (inf_a and inf_b):
        return CANONICAL_NAN
    if zero_b or inf_a:
        return (sign << 31) | POSITIVE_INFINITY
    if inf_b or zero_a:
        return sign << 31
    value_a, _ = _flushed(a)
    value_b, _ = _flushed(b)
    return round_pack(value_a / value_b, mode, sign, flush)


def sqrt(a, mode, flush='after'):
    """FSQRT (manual 9.43): a negative nonzero operand and minus infinity are invalid, a zero (or a denormal, which
    acts as a zero of its own sign) keeps its sign.

    The exact root is irrational unless the operand is a perfect square, so it is computed as an integer square root of
    a scaled integer; when the root is not exact a stand-in strictly inside (r, r + 1) represents it, which rounding
    treats as a point that is neither on a grid point nor on the midpoint (a 25-bit midpoint cannot be a root of a
    24-bit significand: its square would need more than 24 significant bits)."""
    if _is_nan(a):
        return CANONICAL_NAN
    if _is_zero(a):
        return a & SIGN
    if a & SIGN:
        return CANONICAL_NAN
    if _is_inf(a):
        return POSITIVE_INFINITY
    value, _ = _flushed(a)
    # Scale by 4^k so that the integer root has at least 26 bits (the value times 4^k is at least 2^52).
    exponent = _floor_log2(value)
    k = (52 - exponent + 1) // 2
    scaled = value * pow2(2 * k)
    whole, remainder = divmod(scaled.numerator, scaled.denominator)
    root = isqrt(whole)
    assert root.bit_length() >= 26
    exact_root = root * root == whole and remainder == 0
    stand_in = Fraction(root) if exact_root else Fraction(2 * root + 1, 2)
    return round_pack(stand_in * pow2(-k), mode, 0, flush)


def fmac(a0, am, an, mode, flush='after'):
    """FMAC: FR0 * FRm + FRn with a single rounding of the exact result (manual 6.4 and 9.36)."""
    if _is_nan(a0) or _is_nan(am) or _is_nan(an):
        return CANONICAL_NAN
    if (_is_inf(a0) and _is_zero(am)) or (_is_inf(am) and _is_zero(a0)):
        return CANONICAL_NAN
    sign = ((a0 ^ am) >> 31) & 1
    product_inf = _is_inf(a0) or _is_inf(am)
    if product_inf and _is_inf(an):
        return (sign << 31) | POSITIVE_INFINITY if (an >> 31) == sign else CANONICAL_NAN
    if product_inf:
        return (sign << 31) | POSITIVE_INFINITY
    if _is_inf(an):
        return an
    value_a, _ = _flushed(a0)
    value_m, _ = _flushed(am)
    value_n, sign_n = _flushed(an)
    product = value_a * value_m
    total = product + value_n
    if total == 0:
        both_zero = product == 0 and value_n == 0
        return round_pack(total, mode, (sign & sign_n) if both_zero else 0, flush)
    return round_pack(total, mode, 0, flush)


def fmac_double(a0, am, an, mode, flush='after'):
    """Oracle for the two-roundings mutant only: the product is rounded to binary32 first and then added. This is
    NOT the behavior of FMAC, which rounds once; it exists so a test can show that the fused literals separate the
    two."""
    return add(mul(a0, am, mode, flush), an, mode, flush)


def from_int(bits, mode):
    """FLOAT: the 32-bit pattern read as a two's-complement integer, converted to binary32 (never NaN or infinity)."""
    value = bits - (1 << 32) if bits & SIGN else bits
    return round_pack(Fraction(value), mode)


def ftrc(bits):
    """FTRC: truncate toward zero to a 32-bit integer, saturating (manual 9.46). Any NaN gives H'80000000, plus
    infinity and positive overflow H'7FFFFFFF, minus infinity and negative overflow H'80000000, and a denormal is a
    zero."""
    kind = classify(bits)
    if kind in ('snan', 'qnan'):
        return 0x80000000
    negative = bits >> 31
    if kind == 'infinity':
        return 0x80000000 if negative else 0x7FFFFFFF
    value, _ = _flushed(bits)
    whole = abs(value.numerator) // value.denominator
    if negative:
        return 0x80000000 if whole >= 1 << 31 else (-whole) & 0xFFFFFFFF
    return 0x7FFFFFFF if whole >= 1 << 31 else whole


def fneg(bits):
    """FNEG: flip the sign bit only (a NaN or a denormal is left otherwise untouched)."""
    return bits ^ SIGN


def fabs(bits):
    """FABS: clear the sign bit only."""
    return bits & ~SIGN & 0xFFFFFFFF


def _order(bits):
    """A sortable key for a non-NaN value: infinities outside every finite value, a denormal equal to a zero."""
    if _is_inf(bits):
        return (-1 if bits >> 31 else 1, Fraction(0))
    return (0, _flushed(bits)[0])


def fcmp_eq(a, b):
    """FCMP/EQ: 1 when equal after denormal flush (+0 equals -0), 0 otherwise and for any NaN."""
    if _is_nan(a) or _is_nan(b):
        return 0
    return 1 if _order(a) == _order(b) else 0


def fcmp_gt(a, b):
    """FCMP/GT with a = FRn and b = FRm: 1 when FRn > FRm after denormal flush, 0 otherwise and for any NaN."""
    if _is_nan(a) or _is_nan(b):
        return 0
    return 1 if _order(a) > _order(b) else 0


# ---- FPSCR and register banks ---------------------------------------------------------------------
def fpscr_write(value):
    """The stored value after a write: only the low 22 bits are kept."""
    return value & FPSCR_MASK


def fpscr_refused(masked):
    """True when a masked FPSCR value is outside the supported subset.

    Refused: PR=1 (this also covers SZ=1 with PR=1), rounding mode 2 or 3, DN=0, any enable bit.
    Cause bits (17..12) and flag bits (6..2) never cause a refusal."""
    if masked & FPSCR_PR:
        return True
    if (masked & 3) >= 2:
        return True
    if not masked & FPSCR_DN:
        return True
    return bool(masked & FPSCR_ENABLE)


def fr_physical(n, fpscr):
    """Index into a 32-entry array of the physical register behind FRn."""
    if not 0 <= n < 16:
        raise ValueError('register number')
    return n ^ 16 if fpscr & FPSCR_FR else n


def xf_physical(n, fpscr):
    """Index of the physical register behind XFn: the other bank."""
    return fr_physical(n, fpscr ^ FPSCR_FR)


# ---- Register pairs and FMOV address arithmetic -----------------------------------------------------
def dr_physical(n, fpscr):
    """The two physical indexes of DRn (n even), in the front bank: its even word first, then the odd word."""
    if n % 2 or not 0 <= n < 16:
        raise ValueError('pair register number')
    return fr_physical(n, fpscr), fr_physical(n + 1, fpscr)


def xd_physical(n, fpscr):
    """The two physical indexes of XDn (n even), in the other bank."""
    if n % 2 or not 0 <= n < 16:
        raise ValueError('pair register number')
    return xf_physical(n, fpscr), xf_physical(n + 1, fpscr)


def pair_view(field, fpscr):
    """Registers named by a 4-bit field of an FMOV word with SZ=1: an even field is DR, an odd field is the XD pair."""
    return (xd_physical if field & 1 else dr_physical)(field & 14, fpscr)


def pair_addresses(address):
    """Addresses of the (even register word, odd register word): the even register holds the lower address."""
    return address, address + 4


def pair_aligned(address):
    """A pair access is aligned only at a multiple of 8 (a single access only at a multiple of 4)."""
    return address % 8 == 0


def single_aligned(address):
    return address % 4 == 0


def post_increment(rm, pair):
    """Register after FMOV @Rm+: plus 4 for a single, plus 8 for a pair, modulo 2^32."""
    return (rm + (8 if pair else 4)) & 0xFFFFFFFF


def pre_decrement(rn, pair):
    """Address and register after FMOV FRm,@-Rn: minus 4 for a single, minus 8 for a pair, modulo 2^32."""
    return (rn - (8 if pair else 4)) & 0xFFFFFFFF


def indexed_address(r0, rx):
    return (r0 + rx) & 0xFFFFFFFF


def assemble(match, n, m):
    """A move word: the match bits OR n shifted left 8 OR m shifted left 4 (n bits 11..8, m bits 7..4)."""
    return match | (n << 8) | (m << 4)
