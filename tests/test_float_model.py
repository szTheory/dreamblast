"""Self-test of the exact-rational binary32 model (stdlib only, run as python3 -I with asserts on).

Every expected value below is derived by hand in the comment above it (field arithmetic written out), never
produced by running the model. The model is then required to agree with every literal, and four named negative
controls prove the literals cannot be satisfied by accident: a one-ulp perturbation, the wrong rounding mode,
swapped rounding modes and a model that skips input flush must each be rejected with their own reason. The division,
square root, fused multiply-add, conversion, comparison and bit-form literals add controls named after what they
guard (NaN default of the truncation, two roundings, mode swaps, flush variant edge, one ulp, operand order)."""
import importlib.util
from pathlib import Path

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('float_model', ROOT / 'tools/float_model.py')
fm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fm)

RN, RZ = 0, 1
NAN = 0x7FBFFFFF
PINF, NINF = 0x7F800000, 0xFF800000

# Encoding reminder: sign (bit 31), exponent (bits 30..23, bias 127), fraction (bits 22..0); one ulp in [1,2) is 2^-23.
# Each row: (tag, op, a, b, mode, expected, flush variant).
LITERALS = [
    # 1.0 = exponent 127, fraction 0 = 0x3F800000. 1.5 * 2^-24 = 1.1b * 2^-24: exponent 127-24 = 103 = 0x67, fraction
    # MSB set = 0x400000, so (103 << 23) = 0x33800000, plus 0x400000 = 0x33C00000. Value 0.75 ulp of 1.0 (ulp 2^-23).
    # Round to nearest: 0.75 ulp rounds up, 1 + 1 ulp = 0x3F800001. Round toward zero: truncates, 0x3F800000.
    ('divergence', 'add', 0x3F800000, 0x33C00000, RN, 0x3F800001, 'after'),
    ('divergence', 'add', 0x3F800000, 0x33C00000, RZ, 0x3F800000, 'after'),
    # Mirror image with both signs set: -1.0 = 0xBF800000, -(1.5 * 2^-24) = 0xB3C00000. Magnitudes round as above.
    ('divergence', 'add', 0xBF800000, 0xB3C00000, RN, 0xBF800001, 'after'),
    ('divergence', 'add', 0xBF800000, 0xB3C00000, RZ, 0xBF800000, 'after'),
    # Largest finite = 0x7F7FFFFF = (2^24 - 1) * 2^104 = 2^128 - 2^104. Twice it is 2^129 - 2^105 >= 2^128, so
    # round to nearest overflows to infinity 0x7F800000; round toward zero stays at the largest finite 0x7F7FFFFF.
    ('divergence', 'add', 0x7F7FFFFF, 0x7F7FFFFF, RN, 0x7F800000, 'after'),
    ('divergence', 'add', 0x7F7FFFFF, 0x7F7FFFFF, RZ, 0x7F7FFFFF, 'after'),
    ('divergence', 'add', 0xFF7FFFFF, 0xFF7FFFFF, RN, 0xFF800000, 'after'),
    ('divergence', 'add', 0xFF7FFFFF, 0xFF7FFFFF, RZ, 0xFF7FFFFF, 'after'),
    # Largest finite times 2.0 (exponent 128 = 0x40000000) has the same exact value 2^129 - 2^105.
    ('divergence', 'mul', 0x7F7FFFFF, 0x40000000, RN, 0x7F800000, 'after'),
    ('divergence', 'mul', 0x7F7FFFFF, 0x40000000, RZ, 0x7F7FFFFF, 'after'),
    ('divergence', 'mul', 0xFF7FFFFF, 0x40000000, RN, 0xFF800000, 'after'),
    ('divergence', 'mul', 0xFF7FFFFF, 0x40000000, RZ, 0xFF7FFFFF, 'after'),
    # 1.5 = 1.1b = 0x3FC00000. (1 + u) with u = 2^-23 is 0x3F800001. 1.5 * (1 + u) = 1.5 + 1.5u = 1.5 + 1.5 ulp
    # (ulp of [1,2) is u). The candidates are 1.5 + 1 ulp = 0x3FC00001 and 1.5 + 2 ulp = 0x3FC00002, exactly half an
    # ulp from each: a tie. Nearest-even picks the even significand, 0x3FC00002. Toward zero truncates to 0x3FC00001.
    ('divergence', 'mul', 0x3FC00000, 0x3F800001, RN, 0x3FC00002, 'after'),
    ('divergence', 'mul', 0x3FC00000, 0x3F800001, RZ, 0x3FC00001, 'after'),
    # 1.75 = 1.11b: exponent 127, fraction 0.11b * 2^23 = 0x600000, so 0x3F800000 + 0x600000 = 0x3FE00000.
    # 1.75 * (1 + u) = 1.75 + 1.75 ulp: the fractional 0.75 ulp rounds up to 1.75 + 2 ulp = 0x3FE00002 (nearest) and
    # truncates to 1.75 + 1 ulp = 0x3FE00001 (toward zero). With the sign set, 0xBFE00000 gives the mirrored words.
    ('divergence', 'mul', 0x3FE00000, 0x3F800001, RN, 0x3FE00002, 'after'),
    ('divergence', 'mul', 0x3FE00000, 0x3F800001, RZ, 0x3FE00001, 'after'),
    ('divergence', 'mul', 0xBFE00000, 0x3F800001, RN, 0xBFE00002, 'after'),
    ('divergence', 'mul', 0xBFE00000, 0x3F800001, RZ, 0xBFE00001, 'after'),
    # 2^-25: exponent 127-25 = 102 = 0x66, 0x66 << 23 = 0x33000000. 1.0 - 2^-25 lies in [0.5, 1) where the ulp is
    # 2^-24, exactly half way between 1 - 2^-24 = 0x3F7FFFFF (exponent 126, fraction all ones, odd significand) and
    # 1.0 = 0x3F800000 (even significand). Nearest-even gives 1.0; toward zero gives 0x3F7FFFFF.
    ('divergence', 'sub', 0x3F800000, 0x33000000, RN, 0x3F800000, 'after'),
    ('divergence', 'sub', 0x3F800000, 0x33000000, RZ, 0x3F7FFFFF, 'after'),
    # Signed zeros, both modes. +0 = 0x00000000, -0 = 0x80000000. A sum of two zeros keeps the sign only when both
    # are negative; an exact cancellation of nonzero values is +0; a product takes the exclusive or of the signs.
    ('zero', 'add', 0x00000000, 0x00000000, RN, 0x00000000, 'after'),
    ('zero', 'add', 0x80000000, 0x80000000, RN, 0x80000000, 'after'),
    ('zero', 'add', 0x80000000, 0x80000000, RZ, 0x80000000, 'after'),
    ('zero', 'add', 0x00000000, 0x80000000, RN, 0x00000000, 'after'),
    ('zero', 'add', 0x80000000, 0x00000000, RZ, 0x00000000, 'after'),
    ('zero', 'add', 0x3F800000, 0xBF800000, RN, 0x00000000, 'after'),
    ('zero', 'add', 0x3F800000, 0xBF800000, RZ, 0x00000000, 'after'),
    # FSUB negates b first: 1.0 - 1.0 = 1.0 + (-1.0) = +0. -0 - +0 = -0 + -0 = -0. +0 - +0 = +0 + -0 = +0.
    ('zero', 'sub', 0x3F800000, 0x3F800000, RZ, 0x00000000, 'after'),
    ('zero', 'sub', 0x80000000, 0x00000000, RN, 0x80000000, 'after'),
    ('zero', 'sub', 0x00000000, 0x00000000, RN, 0x00000000, 'after'),
    # -1.0 = 0xBF800000. +0 * -1.0 = -0; -0 * -1.0 = +0; 3.0 * -0 = -0 (3.0 = 1.5 * 2 = 0x40400000).
    ('zero', 'mul', 0x00000000, 0xBF800000, RN, 0x80000000, 'after'),
    ('zero', 'mul', 0x80000000, 0xBF800000, RZ, 0x00000000, 'after'),
    ('zero', 'mul', 0x40400000, 0x80000000, RN, 0x80000000, 'after'),
    # 0x00400000 is exponent 0, fraction 0x400000: a denormal (value 2^22 * 2^-149 = 2^-127). With input flush it acts
    # as +0, so 0x00400000 + 0x3F800000 = 1.0, and two of them sum to +0. Without flush the sum would be exactly
    # 2^-127 + 2^-127 = 2^-126 = 0x00800000. 2.0 = 0x40000000; denormal * 2.0 flushes to +0 (unflushed: 2^-126).
    ('denormal', 'add', 0x00400000, 0x3F800000, RN, 0x3F800000, 'after'),
    ('denormal', 'add', 0x00400000, 0x00400000, RN, 0x00000000, 'after'),
    ('denormal', 'add', 0x00400000, 0x00400000, RZ, 0x00000000, 'after'),
    ('denormal', 'mul', 0x00400000, 0x40000000, RN, 0x00000000, 'after'),
    ('denormal', 'mul', 0x80400000, 0x40000000, RZ, 0x80000000, 'after'),
    # -denormal (0x80400000) + +denormal flushes to -0 + +0 = +0. -denormal + -0 flushes to -0 + -0 = -0.
    ('denormal', 'add', 0x80400000, 0x00400000, RN, 0x00000000, 'after'),
    ('denormal', 'add', 0x80400000, 0x80000000, RZ, 0x80000000, 'after'),
    # Denormal results flush to zero of the result sign, in both flush variants and both modes. 0.5 = exponent 126
    # = 0x3F000000. The minimum normal 0x00800000 = 2^-126; times 0.5 is exactly 2^-127, below the minimum normal.
    ('flush', 'mul', 0x00800000, 0x3F000000, RN, 0x00000000, 'after'),
    ('flush', 'mul', 0x00800000, 0x3F000000, RZ, 0x00000000, 'before'),
    ('flush', 'mul', 0x80800000, 0x3F000000, RN, 0x80000000, 'after'),
    ('flush', 'mul', 0x80800000, 0x3F000000, RZ, 0x80000000, 'before'),
    # 0x00800001 = 2^-126 + 2^-149. Subtracting 2^-126 leaves exactly +2^-149, a denormal: result +0. The reverse
    # difference is -2^-149: result -0.
    ('flush', 'sub', 0x00800001, 0x00800000, RN, 0x00000000, 'after'),
    ('flush', 'sub', 0x00800001, 0x00800000, RZ, 0x00000000, 'before'),
    ('flush', 'sub', 0x00800000, 0x00800001, RN, 0x80000000, 'after'),
    ('flush', 'sub', 0x00800000, 0x00800001, RZ, 0x80000000, 'before'),
    # The one edge where the flush variants differ. 18631 = 1.1371 * 2^14 (16384 <= 18631 < 32768), and
    # 18631 * 2^-76 = (18631 / 16384) * 2^-62 = (1 + 2247/16384) * 2^-62: exponent 127-62 = 65 = 0x41, fraction
    # 2247 * 2^9 = 1150464 = 0x118E00, word (65 << 23) + 0x118E00 = 0x20800000 + 0x118E00 = 0x20918E00.
    # 1801 = 1.7588 * 2^10 (1024 <= 1801 < 2048), and 1801 * 2^-75 = (1 + 777/1024) * 2^-65: exponent 127-65 = 62 =
    # 0x3E, fraction 777 * 2^13 = 6365184 = 0x612000, word (62 << 23) + 0x612000 = 0x1F000000 + 0x612000 = 0x1F612000.
    # The exact product is 18631 * 1801 * 2^-151. 18631 * 1801 = 18631 * 1800 + 18631 = 33535800 + 18631 = 33554431 =
    # 2^25 - 1, so the product is (2^25 - 1) * 2^-151 = (1 - 2^-25) * 2^-126, just below the minimum normal. Rounded to
    # 24 significant bits with an unbounded exponent the quantum is 2^-150, the value is 2^24 - 0.5 quanta, a tie that
    # nearest-even resolves to 2^24 quanta = 2^-126: the minimum normal 0x00800000 when flush follows rounding.
    # Flush before rounding sees an exact value below the minimum normal and gives +0. Toward zero never rounds up, so
    # both variants give +0. The manual does not settle which variant is hardware behavior; only the pair is derived.
    ('edge', 'mul', 0x20918E00, 0x1F612000, RN, 0x00800000, 'after'),
    ('edge', 'mul', 0x20918E00, 0x1F612000, RN, 0x00000000, 'before'),
    ('edge', 'mul', 0x20918E00, 0x1F612000, RZ, 0x00000000, 'after'),
    ('edge', 'mul', 0x20918E00, 0x1F612000, RZ, 0x00000000, 'before'),
    # Special values. +inf = 0x7F800000, -inf = 0xFF800000. inf - inf and inf + -inf are invalid, 0 * inf is invalid,
    # all giving the SH-4 canonical NaN 0x7FBFFFFF. Otherwise infinity propagates with its sign.
    ('special', 'sub', PINF, PINF, RN, NAN, 'after'),
    ('special', 'add', PINF, NINF, RZ, NAN, 'after'),
    ('special', 'mul', 0x00000000, PINF, RN, NAN, 'after'),
    ('special', 'mul', NINF, 0x80000000, RZ, NAN, 'after'),
    # A denormal times infinity is zero times infinity once flushed: invalid.
    ('special', 'mul', 0x00000001, PINF, RN, NAN, 'after'),
    ('special', 'add', PINF, 0x3F800000, RN, PINF, 'after'),
    ('special', 'add', PINF, PINF, RZ, PINF, 'after'),
    ('special', 'mul', NINF, 0x40000000, RZ, NINF, 'after'),
    ('special', 'mul', NINF, 0xC0000000, RN, PINF, 'after'),
    ('special', 'sub', 0x3F800000, PINF, RN, NINF, 'after'),
    # SH-4 NaN encoding: fraction MSB (bit 22) set means signalling. 0x7FC00000 has bit 22 set: signalling. 0x7FA00000
    # is 0111 1111 1010 0..0: bit 22 clear, bit 21 set: quiet. Either kind as an input gives 0x7FBFFFFF. For FSUB a
    # NaN b is not negated first, which changes nothing about the result.
    ('nan', 'add', 0x7FC00000, 0x3F800000, RN, NAN, 'after'),
    ('nan', 'add', 0x3F800000, 0x7FA00000, RZ, NAN, 'after'),
    ('nan', 'mul', 0x7FA00000, 0x40000000, RN, NAN, 'after'),
    ('nan', 'mul', 0x3F800000, 0xFFC00000, RZ, NAN, 'after'),
    ('nan', 'sub', 0x3F800000, 0x7FA00000, RN, NAN, 'after'),
    ('nan', 'sub', 0xFFA00000, 0x3F800000, RZ, NAN, 'after'),
    # Ordinary arithmetic. 3.0 = 0x40400000, 2.0 = 0x40000000, 1.0 = 0x3F800000, 2.5 = 1.25 * 2 = 0x40200000,
    # 3.5 = 1.75 * 2 = 0x40600000, -2.0 = 0xC0000000, -3.0 = 0xC0400000.
    ('plain', 'sub', 0x40400000, 0x3F800000, RN, 0x40000000, 'after'),
    ('plain', 'sub', 0x3F800000, 0x40400000, RZ, 0xC0000000, 'after'),
    ('plain', 'sub', 0x40200000, 0xBF800000, RN, 0x40600000, 'after'),
    ('plain', 'mul', 0x40400000, 0x3F800000, RN, 0x40400000, 'after'),
    ('plain', 'mul', 0x40400000, 0x00000000, RZ, 0x00000000, 'after'),
    ('plain', 'mul', 0xC0400000, 0xBF800000, RN, 0x40400000, 'after'),
    ('plain', 'mul', 0x40000000, 0x40000000, RZ, 0x40800000, 'after'),
    ('plain', 'add', 0x3F800000, 0x3F800000, RN, 0x40000000, 'after'),
]

# Hand-derived field readings: (bits, class). Fraction MSB (bit 22, 0x400000) decides signalling for exponent 0xFF.
CLASSES = [
    (0x00000000, 'zero'), (0x80000000, 'zero'),
    (0x00000001, 'denormal'), (0x007FFFFF, 'denormal'), (0x80400000, 'denormal'),
    (0x00800000, 'normal'), (0x7F7FFFFF, 'normal'), (0xBF800000, 'normal'),
    (0x7F800000, 'infinity'), (0xFF800000, 'infinity'),
    (0x7F800001, 'qnan'), (0x7FA00000, 'qnan'), (0x7FBFFFFF, 'qnan'), (0xFFBFFFFF, 'qnan'),
    (0x7FC00000, 'snan'), (0x7FFFFFFF, 'snan'), (0xFFC00000, 'snan'), (0xFFFFFFFF, 'snan'),
]

# Exact values by hand, as (bits, numerator, denominator). 0x33C00000 = 1.5 * 2^-24 = 3 / 2^25; 0x00000001 = 2^-149;
# 0x3F800000 = 1; 0xBF800000 = -1; 0x7F7FFFFF = 2^128 - 2^104 (checked against its own words); 0x40600000 = 3.5 = 7/2.
EXACT = [
    (0x3F800000, 1, 1), (0xBF800000, -1, 1), (0x33C00000, 3, 1 << 25), (0x00000001, 1, 1 << 149),
    (0x40600000, 7, 2), (0x7F7FFFFF, (1 << 128) - (1 << 104), 1),
]

# FPSCR cases by hand. Bits: FR 21 (0x200000), SZ 20 (0x100000), PR 19 (0x80000), DN 18 (0x40000), cause 17..12,
# enable 11..7 (0x800, 0x400, 0x200, 0x100, 0x80), flag 6..2, round mode 1..0. Reset 0x00040001: DN and mode 1.
FPSCR_WRITES = [
    # 0xFFC40001 keeps the low 22 bits: bits 31..22 (0xFFC00000) dropped, leaving 0x40001 plus 0 = 0x00040001.
    (0xFFC40001, 0x00040001), (0x00040001, 0x00040001), (0xFFFFFFFF, 0x003FFFFF), (0x00400000, 0x00000000),
]
FPSCR_REFUSED = [
    (0x00040001, False),   # reset value: DN set, mode 1, nothing else
    (0x000C0001, True),    # PR (0x80000) set
    (0x001C0001, True),    # SZ and PR both set
    (0x00040002, True),    # mode 2
    (0x00040003, True),    # mode 3
    (0x00000001, True),    # DN clear
    (0x00040081, True), (0x00040101, True), (0x00040201, True), (0x00040401, True), (0x00040801, True),  # each enable
    (0x00340001, False),   # SZ and FR set, PR clear: allowed
    (0x00040000, False),   # DN set, mode 0 (nearest)
    (0x00043001, False),   # cause bits 13 and 12 (0x3000) are stale state, not a refusal
    (0x0004007D, False),   # flag bits 6..2 (0x7C) with mode 1
    (0x0007F07D, False),   # every cause bit (0x3F000) and every flag bit: still allowed
]
BANK_VIEW = [
    # (register, fpscr, FR view index, XF view index). FR bit clear: FRn is physical n, XFn is n + 16. FR set: swapped.
    (3, 0x00040001, 3, 19), (0, 0x00040001, 0, 16), (15, 0x00040001, 15, 31),
    (3, 0x00240001, 19, 3), (0, 0x00240001, 16, 0), (15, 0x00240001, 31, 15),
    (5, 0x00340001, 21, 5),
]

counts = {'literals': 0, 'controls': 0}

# Pair views: (field, FPSCR, expected physical indexes).
PAIR_VIEWS = [
    (4, 0x00040001, (4, 5)), (5, 0x00040001, (20, 21)), (6, 0x00040001, (6, 7)), (7, 0x00040001, (22, 23)),
    (4, 0x00240001, (20, 21)), (5, 0x00240001, (4, 5)), (6, 0x00240001, (22, 23)), (7, 0x00240001, (6, 7)),
    (0, 0x00040001, (0, 1)), (1, 0x00240001, (0, 1)), (14, 0x00240001, (30, 31)), (15, 0x00240001, (14, 15)),
]

# Words (match, n, m, expected). FMOV.S @R2+,FR5: F009 | 5<<8 | 2<<4 = F529. FMOV.S FR5,@-R2: F00B | 2<<8 | 5<<4 = F25B.
# FMOV.S @(R0,R2),FR5: F006 | 5<<8 | 2<<4 = F526. FMOV.S FR5,@(R0,R2): F007 | 2<<8 | 5<<4 = F257.
# FMOV FR5,FR3: F00C | 3<<8 | 5<<4 = F35C. FMOV DR4,DR2 (SZ=1): F00C | 2<<8 | 4<<4 = F24C.
# FMOV DR4,XD2: destination field 3 = F00C | 3<<8 | 4<<4 = F34C. FMOV XD4,DR2: source field 5 = F00C | 2<<8 | 5<<4 = F25C.
# FRCHG and FSCHG have no fields: FBFD and F3FD.
WORDS = [
    (0xF009, 5, 2, 0xF529), (0xF00B, 2, 5, 0xF25B), (0xF006, 5, 2, 0xF526), (0xF007, 2, 5, 0xF257),
    (0xF00C, 3, 5, 0xF35C), (0xF00C, 2, 4, 0xF24C), (0xF00C, 3, 4, 0xF34C), (0xF00C, 2, 5, 0xF25C),
    (0xFBFD, 0, 0, 0xFBFD), (0xF3FD, 0, 0, 0xF3FD),
]


def literal(name, got, want):
    counts['literals'] += 1
    assert got == want, '%s: got %r, expected %r' % (name, got, want)


def check_row(row, ops):
    tag, op, a, b, mode, want, flush = row
    got = ops[op](a, b, mode, flush)
    if got == want:
        return
    other = ops[op](a, b, 1 - mode, flush)
    if want == other:
        reason = 'rounding_mode'
    elif abs(got - want) == 1:
        reason = 'one_ulp'
    else:
        reason = 'mismatch'
    raise AssertionError('%s %s %s(0x%08X, 0x%08X) mode %d flush %s: got 0x%08X, expected 0x%08X (%s)' % (
        reason, tag, op, a, b, mode, flush, got, want, reason))


def run_literals(ops, only=None):
    failures = []
    for row in LITERALS:
        if only is not None and row[0] != only:
            continue
        try:
            check_row(row, ops)
        except AssertionError as error:
            failures.append(str(error))
    if failures:
        raise AssertionError('; '.join(failures))


def must_fail(reason, action):
    try:
        action()
    except AssertionError as error:
        assert reason in str(error), 'control %s failed with another reason: %s' % (reason, error)
        counts['controls'] += 1
        return
    raise AssertionError('control %s was not rejected' % reason)


MODEL = {'add': fm.add, 'sub': fm.sub, 'mul': fm.mul}


def swapped(op):
    return lambda a, b, mode, flush='after': MODEL[op](a, b, 1 - mode, flush)


def no_input_flush(op):
    """A model variant that treats a denormal input as the exact tiny value instead of zero."""
    def run(a, b, mode, flush='after'):
        if any(fm.classify(x) in ('snan', 'qnan', 'infinity') for x in (a, b)):
            return MODEL[op](a, b, mode, flush)
        if op == 'mul':
            return fm.round_pack(fm.exact(a) * fm.exact(b), mode, ((a ^ b) >> 31) & 1, flush)
        second = b ^ fm.SIGN if op == 'sub' else b
        both_negative_zero = a == fm.SIGN and second == fm.SIGN
        return fm.round_pack(fm.exact(a) + fm.exact(second), mode, 1 if both_negative_zero else 0, flush)
    return run


# ---- Division, square root, fused multiply-add, conversions, comparisons and bit forms ------------------------
# Each row: (tag, op, args, mode, expected, flush variant). Tags double as the reason name of a negative control where a
# control is named after its tag. Mode is ignored by ftrc, the comparisons, fneg and fabs. Every expected word is derived
# in the comment above it; none was produced by running the model.
# Reminders: 1.0 = 3F800000, 2.0 = 40000000, 3.0 = 40400000, 4.0 = 40800000, 0.5 = 3F000000, minimum normal 2^-126 =
# 00800000, largest finite = 7F7FFFFF = 2^128 - 2^104, u = 2^-23 is one ulp of [1, 2).
MODE_FREE = ('ftrc', 'fcmp_eq', 'fcmp_gt', 'fneg', 'fabs')
LITERALS_B = [
    # ---- FDIV ----
    # 1/3 = 0.010101...b = 1.0101...b * 2^-2: biased exponent 125 = 0x7D, fraction bits 0101...: the 23 kept bits are
    # 01010101010101010101010 = 0x2AAAAA and the next bits 1010... exceed half an ulp. Toward zero keeps 0x2AAAAA:
    # (0x7D << 23) + 0x2AAAAA = 0x3E800000 + 0x2AAAAA = 0x3EAAAAAA; nearest rounds up to 0x3EAAAAAB.
    ('div_mode_swap', 'div', (0x3F800000, 0x40400000), RN, 0x3EAAAAAB, 'after'),
    ('div_mode_swap', 'div', (0x3F800000, 0x40400000), RZ, 0x3EAAAAAA, 'after'),
    # 2/3 = 1.0101...b * 2^-1: exponent 126 = 0x7E, same fraction: 0x3F000000 + 0x2AAAAA = 0x3F2AAAAA, rounded up +1.
    ('div_mode_swap', 'div', (0x40000000, 0x40400000), RN, 0x3F2AAAAB, 'after'),
    ('div_mode_swap', 'div', (0x40000000, 0x40400000), RZ, 0x3F2AAAAA, 'after'),
    # Negative mirror: -1/3 gives the same magnitudes with the sign bit set (sign by exclusive or).
    ('div_mode_swap', 'div', (0xBF800000, 0x40400000), RN, 0xBEAAAAAB, 'after'),
    ('div_mode_swap', 'div', (0xBF800000, 0x40400000), RZ, 0xBEAAAAAA, 'after'),
    # Exact quotients: 6/3 = 2.0 and 1/4 = 0.25 = 2^-2 (exponent 125, 0x3E800000), no rounding in either mode.
    ('div', 'div', (0x40C00000, 0x40400000), RN, 0x40000000, 'after'),
    ('div', 'div', (0x40C00000, 0x40400000), RZ, 0x40000000, 'after'),
    ('div', 'div', (0x3F800000, 0x40800000), RN, 0x3E800000, 'after'),
    ('div', 'div', (0x3F800000, 0x40800000), RZ, 0x3E800000, 'after'),
    # Division by zero: a finite nonzero over a zero is an infinity with the exclusive or of the signs, in both modes.
    ('div', 'div', (0x3F800000, 0x00000000), RN, 0x7F800000, 'after'),
    ('div', 'div', (0x3F800000, 0x00000000), RZ, 0x7F800000, 'after'),
    ('div', 'div', (0xBF800000, 0x00000000), RN, 0xFF800000, 'after'),
    ('div', 'div', (0x3F800000, 0x80000000), RN, 0xFF800000, 'after'),
    ('div', 'div', (0xBF800000, 0x80000000), RZ, 0x7F800000, 'after'),
    # Invalid operations give the canonical NaN: 0/0 (also -0/+0) and infinity over infinity of either sign.
    ('div', 'div', (0x00000000, 0x00000000), RN, NAN, 'after'),
    ('div', 'div', (0x80000000, 0x00000000), RZ, NAN, 'after'),
    ('div', 'div', (PINF, PINF), RN, NAN, 'after'),
    ('div', 'div', (NINF, PINF), RZ, NAN, 'after'),
    # DN=1: a denormal divisor is a zero (1/0.00400000 = infinity, -1/0.00000001 = -infinity); a denormal over a
    # denormal is 0/0; a denormal dividend is a zero, so its quotient is a zero with the exclusive or of the signs.
    ('denormal', 'div', (0x3F800000, 0x00400000), RN, 0x7F800000, 'after'),
    ('denormal', 'div', (0x3F800000, 0x00400000), RZ, 0x7F800000, 'after'),
    ('denormal', 'div', (0xBF800000, 0x00000001), RN, 0xFF800000, 'after'),
    ('denormal', 'div', (0x00000001, 0x00400000), RN, NAN, 'after'),
    ('denormal', 'div', (0x00400000, 0x40000000), RN, 0x00000000, 'after'),
    ('denormal', 'div', (0x80400000, 0x40000000), RN, 0x80000000, 'after'),
    ('denormal', 'div', (0x00400000, 0xC0000000), RZ, 0x80000000, 'after'),
    # Infinities and zeros: finite over infinity is a zero with the exclusive or of the signs, infinity over finite is an
    # infinity with that sign, a zero over a nonzero finite is a zero with that sign.
    ('div', 'div', (0x3F800000, PINF), RN, 0x00000000, 'after'),
    ('div', 'div', (0xBF800000, PINF), RZ, 0x80000000, 'after'),
    ('div', 'div', (0x3F800000, NINF), RN, 0x80000000, 'after'),
    ('div', 'div', (PINF, 0x40000000), RN, PINF, 'after'),
    ('div', 'div', (NINF, 0xC0000000), RZ, PINF, 'after'),
    ('div', 'div', (0x00000000, 0x40400000), RN, 0x00000000, 'after'),
    ('div', 'div', (0x80000000, 0x40400000), RZ, 0x80000000, 'after'),
    # NaN operands on either side give the canonical NaN (0x7FC00000 signalling, 0x7FA00000 quiet).
    ('nan', 'div', (0x7FC00000, 0x3F800000), RN, NAN, 'after'),
    ('nan', 'div', (0x3F800000, 0x7FA00000), RZ, NAN, 'after'),
    # Overflow: the largest finite over 0.5 (0x3F000000) is 2 * (2^128 - 2^104) = 2^129 - 2^105 >= 2^128: nearest gives
    # infinity, toward zero the largest finite; negative mirrors.
    ('div_mode_swap', 'div', (0x7F7FFFFF, 0x3F000000), RN, 0x7F800000, 'after'),
    ('div_mode_swap', 'div', (0x7F7FFFFF, 0x3F000000), RZ, 0x7F7FFFFF, 'after'),
    ('div_mode_swap', 'div', (0xFF7FFFFF, 0x3F000000), RN, 0xFF800000, 'after'),
    ('div_mode_swap', 'div', (0xFF7FFFFF, 0x3F000000), RZ, 0xFF7FFFFF, 'after'),
    # Underflow: the minimum normal over 4.0 (0x40800000) is exactly 2^-128, below the minimum normal, so it flushes to a
    # zero with the exclusive or of the signs; this holds in every flush variant.
    ('flush', 'div', (0x00800000, 0x40800000), RN, 0x00000000, 'after'),
    ('flush', 'div', (0x00800000, 0x40800000), RZ, 0x00000000, 'before'),
    ('flush', 'div', (0x80800000, 0x40800000), RN, 0x80000000, 'after'),
    ('flush', 'div', (0x00800000, 0xC0800000), RZ, 0x80000000, 'grid'),
    # No flush edge exists for division: for a quotient of two normal significands to land just under 2^-126 the
    # significand ratio must be below 1, and then it is at most (2^24 - 2)/(2^24 - 1) = 1 - 1/(2^24 - 1), which is below
    # 1 - 2^-24; every variant needs at least 1 - 2^-25 (after) or 1 - 2^-24 (grid) to round up to 2^-126, so none does.
    # The nearest case: 0x00FFFFFE (exponent 1, significand 0xFFFFFE, value 0xFFFFFE * 2^-149) over 0x3FFFFFFF
    # (exponent 127, significand 0xFFFFFF, value 0xFFFFFF * 2^-23): the quotient is (2^24 - 2)/(2^24 - 1) * 2^-126.
    # In units of 2^-150 (the 24-bit grid below 2^-126) it is (2^24)(2^24 - 2)/(2^24 - 1) = (2^24 - 1) - 1/(2^24 - 1),
    # so nearest gives 2^24 - 1 units and toward zero 2^24 - 2: both below 2^-126, flushed to zero. On the denormal grid
    # (2^-149) it is 2^23 - 1/2 - tiny, just under the half, rounding down to a denormal, also flushed. Every variant
    # and mode therefore gives +0.
    ('flush', 'div', (0x00FFFFFE, 0x3FFFFFFF), RN, 0x00000000, 'after'),
    ('flush', 'div', (0x00FFFFFE, 0x3FFFFFFF), RN, 0x00000000, 'before'),
    ('flush', 'div', (0x00FFFFFE, 0x3FFFFFFF), RN, 0x00000000, 'grid'),
    ('flush', 'div', (0x00FFFFFE, 0x3FFFFFFF), RZ, 0x00000000, 'after'),
    ('flush', 'div', (0x00FFFFFE, 0x3FFFFFFF), RZ, 0x00000000, 'grid'),
    # ---- FSQRT ----
    # sqrt(4) = 2 exactly; sqrt(1) = 1; sqrt(0.25) = 0.5 (0x3E800000 -> 0x3F000000); sqrt(9) = 3: 9 = 1.125 * 2^3, exponent
    # 130 = 0x82, fraction 0.125 * 2^23 = 0x100000, word 0x41100000; sqrt gives 0x40400000.
    ('sqrt', 'sqrt', (0x40800000,), RN, 0x40000000, 'after'),
    ('sqrt', 'sqrt', (0x40800000,), RZ, 0x40000000, 'after'),
    ('sqrt', 'sqrt', (0x3F800000,), RN, 0x3F800000, 'after'),
    ('sqrt', 'sqrt', (0x3E800000,), RZ, 0x3F000000, 'after'),
    ('sqrt', 'sqrt', (0x41100000,), RN, 0x40400000, 'after'),
    # sqrt(2) = 1.41421356237..: 1.41421356237 * 2^23 = 11863283.2 (0xB504F3 with a remainder of .2, below a half): both
    # modes give fraction 0xB504F3 - 0x800000 = 0x3504F3, word 0x3F800000 + 0x3504F3 = 0x3FB504F3.
    ('sqrt', 'sqrt', (0x40000000,), RN, 0x3FB504F3, 'after'),
    ('sqrt', 'sqrt', (0x40000000,), RZ, 0x3FB504F3, 'after'),
    # sqrt(8) = 2 * sqrt(2): same fraction, exponent 128: 0x40000000 + 0x3504F3 = 0x403504F3. sqrt(3) = 1.7320508..:
    # * 2^23 = 14529495.26 (0xDDB3D7, remainder .26): word 0x3F800000 + (0xDDB3D7 - 0x800000) = 0x3FDDB3D7.
    ('sqrt', 'sqrt', (0x41000000,), RN, 0x403504F3, 'after'),
    ('sqrt', 'sqrt', (0x40400000,), RN, 0x3FDDB3D7, 'after'),
    ('sqrt', 'sqrt', (0x40400000,), RZ, 0x3FDDB3D7, 'after'),
    # sqrt(5) = 1.118033988 * 2^1: * 2^23 = 9378748.8 (0x8F1BBC, remainder .8, above a half). Exponent 128: toward zero
    # 0x40000000 + 0x0F1BBC = 0x400F1BBC, nearest rounds up to 0x400F1BBD.
    ('sqrt_mode_swap', 'sqrt', (0x40A00000,), RN, 0x400F1BBD, 'after'),
    ('sqrt_mode_swap', 'sqrt', (0x40A00000,), RZ, 0x400F1BBC, 'after'),
    # sqrt(6) = 1.224744871 * 2^1: * 2^23 = 10273904.6 (0x9CC470, remainder .6): 0x40000000 + 0x1CC470 = 0x401CC470 toward
    # zero, 0x401CC471 to nearest.
    ('sqrt_mode_swap', 'sqrt', (0x40C00000,), RN, 0x401CC471, 'after'),
    ('sqrt_mode_swap', 'sqrt', (0x40C00000,), RZ, 0x401CC470, 'after'),
    # Minimum normal 2^-126 has the root 2^-63: exponent 127 - 63 = 64 = 0x40, word 0x20000000.
    ('sqrt', 'sqrt', (0x00800000,), RN, 0x20000000, 'after'),
    ('sqrt', 'sqrt', (0x00800000,), RZ, 0x20000000, 'after'),
    # Just under a rounding tie: 0x3F800003 = 1 + 3u. sqrt(1 + x) = 1 + x/2 - x^2/8 + ..., so the root is
    # 1 + 3 * 2^-24 - 1.125 * 2^-46 + ..., slightly below 1 + 3 * 2^-24, which is the midpoint of 1 + u (0x3F800001, odd
    # significand) and 1 + 2u (0x3F800002, even). Below the midpoint both modes give 0x3F800001; a root treated as an exact
    # tie would give 0x3F800002 to nearest.
    ('sqrt', 'sqrt', (0x3F800003,), RN, 0x3F800001, 'after'),
    ('sqrt', 'sqrt', (0x3F800003,), RZ, 0x3F800001, 'after'),
    # The largest finite = (2^24 - 1) * 2^104: the root is 2^52 * sqrt(2^24 - 1) = 2^64 * sqrt(1 - 2^-24) =
    # 2^64 (1 - 2^-25 - 2^-51 - ...), just below 2^64 (1 - 2^-25), the midpoint of 2^64 (1 - 2^-24) = 0x5F7FFFFF and 2^64:
    # both modes give 0x5F7FFFFF (exponent 127 + 63 = 190 = 0xBE, fraction all ones).
    ('sqrt', 'sqrt', (0x7F7FFFFF,), RN, 0x5F7FFFFF, 'after'),
    ('sqrt', 'sqrt', (0x7F7FFFFF,), RZ, 0x5F7FFFFF, 'after'),
    # Zeros keep their sign; a negative or minus-infinity operand is invalid; plus infinity is plus infinity; a
    # denormal flushes to a zero of its own sign first (-0 stays -0, so a negative denormal gives -0); NaN gives NaN.
    ('sqrt', 'sqrt', (0x00000000,), RN, 0x00000000, 'after'),
    ('sqrt', 'sqrt', (0x80000000,), RN, 0x80000000, 'after'),
    ('sqrt', 'sqrt', (0x80000000,), RZ, 0x80000000, 'after'),
    ('sqrt', 'sqrt', (0xBF800000,), RN, NAN, 'after'),
    ('sqrt', 'sqrt', (NINF,), RZ, NAN, 'after'),
    ('sqrt', 'sqrt', (PINF,), RN, PINF, 'after'),
    ('denormal', 'sqrt', (0x80400000,), RN, 0x80000000, 'after'),
    ('denormal', 'sqrt', (0x80000001,), RZ, 0x80000000, 'after'),
    ('denormal', 'sqrt', (0x00400000,), RN, 0x00000000, 'after'),
    ('nan', 'sqrt', (0x7FC00000,), RN, NAN, 'after'),
    ('nan', 'sqrt', (0x7FA00000,), RZ, NAN, 'after'),
    # No flush edge exists for the square root: the root of any normal number is at least 2^-63, far above 2^-126, so no
    # result is ever denormal or near it.
    # ---- FMAC ----
    # Double rounding. FR0 = FRm = 0x3F800001 = 1 + u, FRn = 0xBF800002 = -(1 + 2u). The exact product is 1 + 2u + u^2, so
    # fused FR0*FRm + FRn = u^2 = 2^-46: exponent 127 - 46 = 81 = 0x51, word 0x28800000, in both modes. Two roundings
    # first round the product to 24 bits: u^2 is far below half an ulp, so it becomes 1 + 2u and the sum is +0.
    ('fmac_two_roundings', 'fmac', (0x3F800001, 0x3F800001, 0xBF800002), RN, 0x28800000, 'after'),
    ('fmac_two_roundings', 'fmac', (0x3F800001, 0x3F800001, 0xBF800002), RZ, 0x28800000, 'after'),
    ('fmac_double_rounding', 'fmac_double', (0x3F800001, 0x3F800001, 0xBF800002), RN, 0x00000000, 'after'),
    ('fmac_double_rounding', 'fmac_double', (0x3F800001, 0x3F800001, 0xBF800002), RZ, 0x00000000, 'after'),
    # A second separation, by overflow: 2 * max - max. Fused: 2^129 - 2^105 - (2^128 - 2^104) = 2^128 - 2^104 = max finite
    # 0x7F7FFFFF in both modes. Two roundings: the product 2^129 - 2^105 overflows (nearest: infinity; toward zero: max),
    # then infinity + (-max) is infinity and max + (-max) is +0.
    ('fmac_two_roundings', 'fmac', (0x7F7FFFFF, 0x40000000, 0xFF7FFFFF), RN, 0x7F7FFFFF, 'after'),
    ('fmac_two_roundings', 'fmac', (0x7F7FFFFF, 0x40000000, 0xFF7FFFFF), RZ, 0x7F7FFFFF, 'after'),
    ('fmac_double_rounding', 'fmac_double', (0x7F7FFFFF, 0x40000000, 0xFF7FFFFF), RN, 0x7F800000, 'after'),
    ('fmac_double_rounding', 'fmac_double', (0x7F7FFFFF, 0x40000000, 0xFF7FFFFF), RZ, 0x00000000, 'after'),
    # Plain: 2 * 3 + 1 = 7 = 1.75 * 4: exponent 129 = 0x81, fraction 0.75 * 2^23 = 0x600000: 0x40800000 + 0x600000 =
    # 0x40E00000. 2 * 3 - 1 = 5 = 1.25 * 4: fraction 0x200000: 0x40A00000. (-2) * 3 + 7 = 1.0. 3 * 0.5 + 0.5 = 2.0.
    ('fmac', 'fmac', (0x40000000, 0x40400000, 0x3F800000), RN, 0x40E00000, 'after'),
    ('fmac', 'fmac', (0x40000000, 0x40400000, 0x3F800000), RZ, 0x40E00000, 'after'),
    ('fmac', 'fmac', (0x40000000, 0x40400000, 0xBF800000), RN, 0x40A00000, 'after'),
    ('fmac', 'fmac', (0xC0000000, 0x40400000, 0x40E00000), RZ, 0x3F800000, 'after'),
    ('fmac', 'fmac', (0x40400000, 0x3F000000, 0x3F000000), RN, 0x40000000, 'after'),
    # Operand roles: FR0 and FRm are the factors, FRn the addend, and the product is symmetric in FR0 and FRm.
    ('fmac', 'fmac', (0x40400000, 0x40000000, 0x3F800000), RN, 0x40E00000, 'after'),
    # Rounding modes on the product: 1.5 * (1 + u) = 1.5 + 1.5u. Half way between 1.5 + u (0x3FC00001, odd) and
    # 1.5 + 2u (0x3FC00002, even): nearest gives 0x3FC00002, toward zero 0x3FC00001 (addend +0).
    ('fmac', 'fmac', (0x3FC00000, 0x3F800001, 0x00000000), RN, 0x3FC00002, 'after'),
    ('fmac', 'fmac', (0x3FC00000, 0x3F800001, 0x00000000), RZ, 0x3FC00001, 'after'),
    # Sticky bits from a large exponent gap. Product 1.0 plus the addend 2^-25 = 0x33000000 is 1 + 0.25 ulp: nearest and
    # toward zero both give 1.0. A product of 1.0 * 2^-24 (1 + u) = 2^-24 + 2^-47 (0x33800001) plus 1.0 is 1 + 2^-24 + 2^-47:
    # just above the midpoint 1 + 2^-24 of 1.0 and 1 + u, so nearest gives 0x3F800001 (a lost tail would tie to even
    # 0x3F800000) and toward zero 0x3F800000.
    ('fmac', 'fmac', (0x3F800000, 0x33000000, 0x3F800000), RN, 0x3F800000, 'after'),
    ('fmac', 'fmac', (0x3F800000, 0x33000000, 0x3F800000), RZ, 0x3F800000, 'after'),
    ('fmac', 'fmac', (0x3F800000, 0x33800001, 0x3F800000), RN, 0x3F800001, 'after'),
    ('fmac', 'fmac', (0x3F800000, 0x33800001, 0x3F800000), RZ, 0x3F800000, 'after'),
    # Subtracting a tiny addend of huge gap: 1.0 - 2^-126 (addend 0x80800000): nearest gives 1.0, toward zero the largest
    # value below 1.0, 0x3F7FFFFF.
    ('fmac', 'fmac', (0x3F800000, 0x3F800000, 0x80800000), RN, 0x3F800000, 'after'),
    ('fmac', 'fmac', (0x3F800000, 0x3F800000, 0x80800000), RZ, 0x3F7FFFFF, 'after'),
    # Exact cancellation 2*3 - 6 is +0 in both modes; a product -0 (-0 * 1) plus -0 is -0; plus +0 it is +0; a product +0
    # plus -0 is +0 (opposite zeros add to +0).
    ('fmac', 'fmac', (0x40000000, 0x40400000, 0xC0C00000), RN, 0x00000000, 'after'),
    ('fmac', 'fmac', (0x40000000, 0x40400000, 0xC0C00000), RZ, 0x00000000, 'after'),
    ('fmac', 'fmac', (0x80000000, 0x3F800000, 0x80000000), RN, 0x80000000, 'after'),
    ('fmac', 'fmac', (0x80000000, 0x3F800000, 0x00000000), RZ, 0x00000000, 'after'),
    ('fmac', 'fmac', (0x00000000, 0x3F800000, 0x80000000), RN, 0x00000000, 'after'),
    # Invalid and special: zero times infinity (either factor, a denormal counting as zero) is the canonical NaN; a product
    # infinity plus the opposite infinity is the canonical NaN; the same infinity propagates; a finite product plus an
    # infinity addend is that infinity; any NaN operand gives the canonical NaN.
    ('fmac', 'fmac', (PINF, 0x00000000, 0x3F800000), RN, NAN, 'after'),
    ('fmac', 'fmac', (0x00000000, PINF, 0x3F800000), RZ, NAN, 'after'),
    ('fmac', 'fmac', (PINF, 0x00000001, 0x3F800000), RN, NAN, 'after'),
    ('fmac', 'fmac', (PINF, 0x3F800000, NINF), RN, NAN, 'after'),
    ('fmac', 'fmac', (PINF, 0x3F800000, PINF), RZ, PINF, 'after'),
    ('fmac', 'fmac', (PINF, 0xBF800000, 0x3F800000), RN, NINF, 'after'),
    ('fmac', 'fmac', (0x3F800000, 0x40000000, NINF), RN, NINF, 'after'),
    ('nan', 'fmac', (0x7FC00000, 0x3F800000, 0x3F800000), RN, NAN, 'after'),
    ('nan', 'fmac', (0x3F800000, 0x7FA00000, 0x3F800000), RZ, NAN, 'after'),
    ('nan', 'fmac', (0x3F800000, 0x3F800000, 0x7FC12345), RN, NAN, 'after'),
    # DN=1: a denormal addend is a zero (2*3 + denormal = 6.0 = 0x40C00000), a denormal factor makes the product a zero
    # (denormal * 3 + 1.0 = 1.0).
    ('denormal', 'fmac', (0x40000000, 0x40400000, 0x00400000), RN, 0x40C00000, 'after'),
    ('denormal', 'fmac', (0x00400000, 0x40400000, 0x3F800000), RZ, 0x3F800000, 'after'),
    # Overflow in one rounding: max * 2 + 0 = 2^129 - 2^105: nearest infinity, toward zero max finite.
    ('fmac', 'fmac', (0x7F7FFFFF, 0x40000000, 0x00000000), RN, 0x7F800000, 'after'),
    ('fmac', 'fmac', (0x7F7FFFFF, 0x40000000, 0x00000000), RZ, 0x7F7FFFFF, 'after'),
    # Underflow: 2^-126 * 0.5 = 2^-127, below the minimum normal, flushes to a zero with the sign of the exact result.
    ('flush', 'fmac', (0x00800000, 0x3F000000, 0x00000000), RN, 0x00000000, 'after'),
    ('flush', 'fmac', (0x80800000, 0x3F000000, 0x00000000), RZ, 0x80000000, 'after'),
    # The flush edge, reached through the addend: FR0 = 2^-76 = 0x19800000 (exponent 127 - 76 = 51 = 0x33), FRm = -2^-75 =
    # 0x9A000000 (exponent 52 = 0x34), product -2^-151, FRn = 2^-126 = 0x00800000. The exact sum is 2^-126 - 2^-151 =
    # (1 - 2^-25) * 2^-126, the tie of the mul edge literal: with 24 significant bits (quantum 2^-150) it is 2^24 - 0.5
    # quanta and nearest-even gives 2^24 quanta = 2^-126 = 0x00800000, flushed after rounding stays 0x00800000; flushed
    # before rounding the exact value is under the minimum normal: +0. Toward zero truncates to 2^24 - 1 quanta, below
    # the minimum normal: +0 in both. On the denormal grid (quantum 2^-149) the value is 2^23 - 0.25 quanta and rounds to
    # 2^23 = 0x00800000 to nearest, to 2^23 - 1 (denormal, flushed) toward zero.
    ('flush_variant_edge', 'fmac', (0x19800000, 0x9A000000, 0x00800000), RN, 0x00800000, 'after'),
    ('flush_variant_edge', 'fmac', (0x19800000, 0x9A000000, 0x00800000), RN, 0x00000000, 'before'),
    ('flush_variant_edge', 'fmac', (0x19800000, 0x9A000000, 0x00800000), RN, 0x00800000, 'grid'),
    ('flush_variant_edge', 'fmac', (0x19800000, 0x9A000000, 0x00800000), RZ, 0x00000000, 'after'),
    ('flush_variant_edge', 'fmac', (0x19800000, 0x9A000000, 0x00800000), RZ, 0x00000000, 'before'),
    ('flush_variant_edge', 'fmac', (0x19800000, 0x9A000000, 0x00800000), RZ, 0x00000000, 'grid'),
    # The same edge reached through the product, with FRn = +0: the product of the mul edge literal, 0x20918E00 *
    # 0x1F612000 = (2^25 - 1) * 2^-151, derived above.
    ('flush_variant_edge', 'fmac', (0x20918E00, 0x1F612000, 0x00000000), RN, 0x00800000, 'after'),
    ('flush_variant_edge', 'fmac', (0x20918E00, 0x1F612000, 0x00000000), RN, 0x00000000, 'before'),
    ('flush_variant_edge', 'fmac', (0x20918E00, 0x1F612000, 0x00000000), RN, 0x00800000, 'grid'),
    ('flush_variant_edge', 'fmac', (0x20918E00, 0x1F612000, 0x00000000), RZ, 0x00000000, 'after'),
    # The worked example of the manual's underflow notice (FMUL 0x00FFF000 * 0x3F000800, nearest, DN=1, result
    # 0x00800000): 0x00FFF000 = 0xFFF000 * 2^-149 (exponent field 1, significand 0xFFF000), 0x3F000800 = 0x800800 * 2^-24,
    # so the exact product is 0xFFF * 2^12 * 0x1001 * 2^11 * 2^-173 = (2^24 - 1) * 2^-150 = 2^-126 - 2^-150 (4095 * 4097 =
    # 4096^2 - 1). With a 24-bit significand that is exact (nothing to round) and below the minimum normal, so flush after
    # rounding and flush before rounding both give +0. On the denormal grid it is the tie 2^23 - 0.5 quanta, which
    # nearest-even takes up to 2^23 = 0x00800000, the manual's result. Toward zero gives a denormal, flushed: +0.
    ('flush_variant_edge', 'mul', (0x00FFF000, 0x3F000800), RN, 0x00000000, 'after'),
    ('flush_variant_edge', 'mul', (0x00FFF000, 0x3F000800), RN, 0x00000000, 'before'),
    ('flush_variant_edge', 'mul', (0x00FFF000, 0x3F000800), RN, 0x00800000, 'grid'),
    ('flush_variant_edge', 'mul', (0x00FFF000, 0x3F000800), RZ, 0x00000000, 'grid'),
    ('flush_variant_edge', 'fmac', (0x00FFF000, 0x3F000800, 0x00000000), RN, 0x00800000, 'grid'),
    # ---- FLOAT (signed 32-bit integer in FPUL to binary32) ----
    # 0 -> +0; 1 -> 1.0; -1 = 0xFFFFFFFF -> -1.0 = 0xBF800000; 2 -> 2.0; -5 = 0xFFFFFFFB -> -5.0 = -1.25 * 4 = 0xC0A00000;
    # 255 = 1.1111111b * 2^7: exponent 134 = 0x86, fraction 1111111 followed by zeros = 0x7F0000: 0x43000000 + 0x7F0000 =
    # 0x437F0000; 2^23 = exponent 150 = 0x96: 0x4B000000; 2^24 - 1 = 0x00FFFFFF fits 24 bits: exponent 150, fraction all
    # ones: 0x4B7FFFFF.
    ('convert', 'float', (0x00000000,), RN, 0x00000000, 'after'),
    ('convert', 'float', (0x00000001,), RZ, 0x3F800000, 'after'),
    ('convert', 'float', (0xFFFFFFFF,), RN, 0xBF800000, 'after'),
    ('convert', 'float', (0x00000002,), RN, 0x40000000, 'after'),
    ('convert', 'float', (0xFFFFFFFB,), RZ, 0xC0A00000, 'after'),
    ('convert', 'float', (0x000000FF,), RN, 0x437F0000, 'after'),
    ('convert', 'float', (0x00800000,), RN, 0x4B000000, 'after'),
    ('convert', 'float', (0x00FFFFFF,), RZ, 0x4B7FFFFF, 'after'),
    # 2^24 + 1 = 0x01000001 (25 bits, the quantum is 2): a tie between 2^24 and 2^24 + 2; nearest-even picks 2^24 =
    # exponent 151 = 0x97, 0x4B800000; toward zero too. 2^24 + 2 is exact: fraction 1, 0x4B800001. 2^24 + 3 =
    # 0x01000003 is a tie between 2^24 + 2 (odd significand) and 2^24 + 4 (even, fraction 2): nearest gives 0x4B800002,
    # toward zero 0x4B800001. Negatives mirror: -(2^24 + 1) = 0xFEFFFFFF -> 0xCB800000 in both modes; -(2^24 + 3) =
    # 0xFEFFFFFD -> 0xCB800002 (nearest), 0xCB800001 (toward zero).
    ('convert', 'float', (0x01000001,), RN, 0x4B800000, 'after'),
    ('convert', 'float', (0x01000001,), RZ, 0x4B800000, 'after'),
    ('convert', 'float', (0x01000002,), RN, 0x4B800001, 'after'),
    ('convert', 'float', (0x01000003,), RN, 0x4B800002, 'after'),
    ('convert', 'float', (0x01000003,), RZ, 0x4B800001, 'after'),
    ('convert', 'float', (0xFEFFFFFF,), RN, 0xCB800000, 'after'),
    ('convert', 'float', (0xFEFFFFFD,), RN, 0xCB800002, 'after'),
    ('convert', 'float', (0xFEFFFFFD,), RZ, 0xCB800001, 'after'),
    # 2^31 - 1 = 0x7FFFFFFF: nearest rounds up to 2^31 (exponent 158 = 0x9E, 0x4F000000); toward zero gives
    # (2^24 - 1) * 2^7 = 1.fffffe * 2^30: exponent 157 = 0x9D, 0x4E800000 + 0x7FFFFF = 0x4EFFFFFF. 2^31 - 64 = 0x7FFFFFC0
    # is the tie between 2^31 - 128 (odd significand) and 2^31 (even): nearest 0x4F000000, toward zero 0x4EFFFFFF.
    # -2^31 = 0x80000000 -> 0xCF000000; -(2^31 - 1) = 0x80000001: nearest 0xCF000000, toward zero 0xCEFFFFFF.
    ('convert', 'float', (0x7FFFFFFF,), RN, 0x4F000000, 'after'),
    ('convert', 'float', (0x7FFFFFFF,), RZ, 0x4EFFFFFF, 'after'),
    ('convert', 'float', (0x7FFFFFC0,), RN, 0x4F000000, 'after'),
    ('convert', 'float', (0x7FFFFFC0,), RZ, 0x4EFFFFFF, 'after'),
    ('convert', 'float', (0x80000000,), RN, 0xCF000000, 'after'),
    ('convert', 'float', (0x80000000,), RZ, 0xCF000000, 'after'),
    ('convert', 'float', (0x80000001,), RN, 0xCF000000, 'after'),
    ('convert', 'float', (0x80000001,), RZ, 0xCEFFFFFF, 'after'),
    # ---- FTRC (truncate toward zero, saturating; mode and flush do not matter) ----
    # 0x4EFFFFFF = 1.fffffe * 2^30 = (2^24 - 1) * 2^7 = 2^31 - 128 = 0x7FFFFF80. 0x4F000000 = 2^31 is out of range:
    # 0x7FFFFFFF; so are 0x5F000000 (2^63) and the largest finite 0x7F7FFFFF.
    ('convert', 'ftrc', (0x4EFFFFFF,), RN, 0x7FFFFF80, 'after'),
    ('convert', 'ftrc', (0x4F000000,), RN, 0x7FFFFFFF, 'after'),
    ('convert', 'ftrc', (0x5F000000,), RN, 0x7FFFFFFF, 'after'),
    ('convert', 'ftrc', (0x7F7FFFFF,), RN, 0x7FFFFFFF, 'after'),
    # -2^31 = 0xCF000000 is in range and converts to 0x80000000; 0xCF000001 = -(2^31 + 256) saturates to the same word;
    # 0xCEFFFFFF = -(2^31 - 128) = 0x80000080 (2^32 - (2^31 - 128) = 2^31 + 128).
    ('convert', 'ftrc', (0xCF000000,), RN, 0x80000000, 'after'),
    ('convert', 'ftrc', (0xCF000001,), RN, 0x80000000, 'after'),
    ('convert', 'ftrc', (0xCEFFFFFF,), RN, 0x80000080, 'after'),
    # Infinities: +INF -> +MAX 0x7FFFFFFF, -INF -> -MAX 0x80000000. Every NaN, quiet or signalling, either sign, gives
    # -MAX 0x80000000 (the manual table; not +MAX).
    ('convert', 'ftrc', (PINF,), RN, 0x7FFFFFFF, 'after'),
    ('convert', 'ftrc', (NINF,), RN, 0x80000000, 'after'),
    ('ftrc_nan_default', 'ftrc', (0x7FBFFFFF,), RN, 0x80000000, 'after'),
    ('ftrc_nan_default', 'ftrc', (0x7FC00000,), RN, 0x80000000, 'after'),
    ('ftrc_nan_default', 'ftrc', (0x7FA00000,), RN, 0x80000000, 'after'),
    ('ftrc_nan_default', 'ftrc', (0xFFC00000,), RN, 0x80000000, 'after'),
    # Truncation: 0x3F7FFFFF = 1 - 2^-24 -> 0; -0.99999994 = 0xBF7FFFFF -> 0; 1.0 -> 1; -1.0 = 0xBF800000 -> 0xFFFFFFFF;
    # -1.5 = 0xBFC00000 -> -1 = 0xFFFFFFFF; 3.0 -> 3; pi = 0x40490FDB (1.5707964 * 2) -> 3; -pi = 0xC0490FDB -> -3 =
    # 0xFFFFFFFD; 2^23 + 1 = 0x4B000001 (1 + 2^-23 times 2^23) -> 0x00800001.
    ('convert', 'ftrc', (0x3F7FFFFF,), RN, 0x00000000, 'after'),
    ('convert', 'ftrc', (0xBF7FFFFF,), RN, 0x00000000, 'after'),
    ('convert', 'ftrc', (0x3F800000,), RN, 0x00000001, 'after'),
    ('convert', 'ftrc', (0xBF800000,), RN, 0xFFFFFFFF, 'after'),
    ('convert', 'ftrc', (0xBFC00000,), RN, 0xFFFFFFFF, 'after'),
    ('convert', 'ftrc', (0x40400000,), RN, 0x00000003, 'after'),
    ('convert', 'ftrc', (0x40490FDB,), RN, 0x00000003, 'after'),
    ('convert', 'ftrc', (0xC0490FDB,), RN, 0xFFFFFFFD, 'after'),
    ('convert', 'ftrc', (0x4B000001,), RN, 0x00800001, 'after'),
    # Zeros and DN=1 denormals (treated as 0): +0, -0 and both denormal signs give 0.
    ('denormal', 'ftrc', (0x00000000,), RN, 0x00000000, 'after'),
    ('denormal', 'ftrc', (0x80000000,), RN, 0x00000000, 'after'),
    ('denormal', 'ftrc', (0x00400000,), RN, 0x00000000, 'after'),
    ('denormal', 'ftrc', (0x80000001,), RN, 0x00000000, 'after'),
    # ---- FCMP/EQ (FRn == FRm) and FCMP/GT (FRn > FRm); arguments are (FRn, FRm), result 1 or 0 ----
    # Equal and unequal values; +0 equals -0; denormals flush to zeros so they equal zero and each other whatever their
    # sign; infinities compare with themselves; NaN is never equal, even to itself.
    ('compare', 'fcmp_eq', (0x3F800000, 0x3F800000), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (0x3F800000, 0x40000000), RN, 0, 'after'),
    ('compare', 'fcmp_eq', (0x3F800000, 0x3F800001), RN, 0, 'after'),
    ('compare', 'fcmp_eq', (0xBF800000, 0xBF800000), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (0x00000000, 0x80000000), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (0x80000000, 0x00000000), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (0x00400000, 0x00000000), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (0x00000001, 0x80000001), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (0x00400000, 0x00800000), RN, 0, 'after'),
    ('compare', 'fcmp_eq', (PINF, PINF), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (PINF, NINF), RN, 0, 'after'),
    ('compare', 'fcmp_eq', (NINF, NINF), RN, 1, 'after'),
    ('compare', 'fcmp_eq', (0x7FC00000, 0x7FC00000), RN, 0, 'after'),
    ('compare', 'fcmp_eq', (0x7FC00000, 0x3F800000), RN, 0, 'after'),
    ('compare', 'fcmp_eq', (0x3F800000, 0x7FA00000), RN, 0, 'after'),
    # GT: strictly greater only. Argument order is (FRn, FRm): 2.0 > 1.0 is 1 and 1.0 > 2.0 is 0 (compare_order control).
    ('compare_order', 'fcmp_gt', (0x40000000, 0x3F800000), RN, 1, 'after'),
    ('compare_order', 'fcmp_gt', (0x3F800000, 0x40000000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x3F800000, 0x3F800000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0xBF800000, 0xC0000000), RN, 1, 'after'),
    ('compare', 'fcmp_gt', (0xC0000000, 0xBF800000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x00000000, 0x80000000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x80000000, 0x00000000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x00400000, 0x00000000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x00400000, 0x80400000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x00800000, 0x00400000), RN, 1, 'after'),
    ('compare', 'fcmp_gt', (0x3F800000, 0x80400000), RN, 1, 'after'),
    ('compare', 'fcmp_gt', (PINF, 0x3F800000), RN, 1, 'after'),
    ('compare', 'fcmp_gt', (0x3F800000, PINF), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x3F800000, NINF), RN, 1, 'after'),
    ('compare', 'fcmp_gt', (NINF, 0x3F800000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (PINF, PINF), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (NINF, NINF), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (PINF, NINF), RN, 1, 'after'),
    ('compare', 'fcmp_gt', (0x7FC00000, 0x3F800000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x3F800000, 0x7FC00000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (0x7FA00000, 0x7FA00000), RN, 0, 'after'),
    ('compare', 'fcmp_gt', (PINF, 0x7FC00000), RN, 0, 'after'),
    # ---- FNEG and FABS: sign bit only, nothing else touched (no flush, no NaN canonicalisation) ----
    # 1.0 -> -1.0; +0 <-> -0; denormal 0x00400000 -> 0x80400000 (kept, not flushed); 0x00000001 -> 0x80000001;
    # +INF -> -INF; NaN 0x7FC12345 -> 0xFFC12345 and 0x7FA00000 -> 0xFFA00000 (payload kept).
    ('bits', 'fneg', (0x3F800000,), RN, 0xBF800000, 'after'),
    ('bits', 'fneg', (0x00000000,), RN, 0x80000000, 'after'),
    ('bits', 'fneg', (0x80000000,), RN, 0x00000000, 'after'),
    ('bits', 'fneg', (0x00400000,), RN, 0x80400000, 'after'),
    ('bits', 'fneg', (0x00000001,), RN, 0x80000001, 'after'),
    ('bits', 'fneg', (PINF,), RN, NINF, 'after'),
    ('bits', 'fneg', (0x7FC12345,), RN, 0xFFC12345, 'after'),
    ('bits', 'fneg', (0x7FA00000,), RN, 0xFFA00000, 'after'),
    ('bits', 'fabs', (0xBF800000,), RN, 0x3F800000, 'after'),
    ('bits', 'fabs', (0x3F800000,), RN, 0x3F800000, 'after'),
    ('bits', 'fabs', (0x80000000,), RN, 0x00000000, 'after'),
    ('bits', 'fabs', (0x80400000,), RN, 0x00400000, 'after'),
    ('bits', 'fabs', (NINF,), RN, PINF, 'after'),
    ('bits', 'fabs', (0xFFC12345,), RN, 0x7FC12345, 'after'),
    ('bits', 'fabs', (0xFFFFFFFF,), RN, 0x7FFFFFFF, 'after'),
]

FLUSH_ALL = ('after', 'before', 'grid')
OPS_B = {
    'div': lambda a, mode, flush: fm.div(a[0], a[1], mode, flush),
    'sqrt': lambda a, mode, flush: fm.sqrt(a[0], mode, flush),
    'fmac': lambda a, mode, flush: fm.fmac(a[0], a[1], a[2], mode, flush),
    'fmac_double': lambda a, mode, flush: fm.fmac_double(a[0], a[1], a[2], mode, flush),
    'mul': lambda a, mode, flush: fm.mul(a[0], a[1], mode, flush),
    'float': lambda a, mode, flush: fm.from_int(a[0], mode),
    'ftrc': lambda a, mode, flush: fm.ftrc(a[0]),
    'fcmp_eq': lambda a, mode, flush: fm.fcmp_eq(a[0], a[1]),
    'fcmp_gt': lambda a, mode, flush: fm.fcmp_gt(a[0], a[1]),
    'fneg': lambda a, mode, flush: fm.fneg(a[0]),
    'fabs': lambda a, mode, flush: fm.fabs(a[0]),
}


def check_b(row, ops):
    tag, op, args, mode, want, flush = row
    got = ops[op](args, mode, flush)
    if got == want:
        return
    reason = 'mismatch'
    if op not in MODE_FREE and ops[op](args, 1 - mode, flush) == want:
        reason = 'rounding_mode'
    elif op not in MODE_FREE and abs(got - want) == 1:
        reason = 'one_ulp'
    raise AssertionError('%s %s %s%s mode %d flush %s: got 0x%08X, expected 0x%08X (%s)' % (
        reason, tag, op, tuple('0x%08X' % x for x in args), mode, flush, got, want, reason))


def run_b(ops, only=None, flush_only=None):
    failures = []
    for row in LITERALS_B:
        if only is not None and row[0] != only:
            continue
        if flush_only is not None and row[5] != flush_only:
            continue
        try:
            check_b(row, ops)
        except AssertionError as error:
            failures.append(str(error))
    if failures:
        raise AssertionError('; '.join(failures))


def b_ops(**overrides):
    ops = dict(OPS_B)
    ops.update(overrides)
    return ops


def run_b_controls():
    ops = OPS_B
    # ftrc_nan_default: a conversion that gives +MAX for a NaN fails the NaN literals.
    def ftrc_plus(a, mode, flush):
        return 0x7FFFFFFF if fm.classify(a[0]) in ('snan', 'qnan') else fm.ftrc(a[0])
    must_fail('ftrc_nan_default', lambda: run_b(b_ops(ftrc=ftrc_plus), only='ftrc_nan_default'))
    # fmac_two_roundings: rounding the product first (the double-rounding oracle) fails the fused literals.
    must_fail('fmac_two_roundings', lambda: run_b(b_ops(fmac=OPS_B['fmac_double']), only='fmac_two_roundings'))
    # sqrt_mode_swap and div_mode_swap: a swapped rounding mode fails the divergence literals.
    must_fail('sqrt_mode_swap', lambda: run_b(b_ops(sqrt=lambda a, mode, flush: fm.sqrt(a[0], 1 - mode, flush)),
                                                 only='sqrt_mode_swap'))
    must_fail('div_mode_swap', lambda: run_b(b_ops(div=lambda a, mode, flush: fm.div(a[0], a[1], 1 - mode, flush)),
                                                only='div_mode_swap'))
    # flush_variant_edge: forcing the before variant fails every edge literal that expects the after result (and the
    # grid variant fails the ones that expect the other two), while each variant passes its own rows.
    def forced(variant):
        return b_ops(mul=lambda a, mode, flush: fm.mul(a[0], a[1], mode, variant),
                     fmac=lambda a, mode, flush: fm.fmac(a[0], a[1], a[2], mode, variant))
    must_fail('flush_variant_edge', lambda: run_b(forced('before'), only='flush_variant_edge', flush_only='after'))
    must_fail('flush_variant_edge', lambda: run_b(forced('after'), only='flush_variant_edge', flush_only='grid'))
    run_b(ops, only='flush_variant_edge')
    # one_ulp: a literal moved by one ulp is rejected, for a division, a square root and a fused multiply-add.
    for row in (('div', 'div', (0x3F800000, 0x40400000), RN, 0x3EAAAAAC, 'after'),
                ('sqrt', 'sqrt', (0x40000000,), RN, 0x3FB504F4, 'after'),
                ('fmac', 'fmac', (0x40000000, 0x40400000, 0x3F800000), RN, 0x40E00001, 'after')):
        must_fail('one_ulp', lambda row=row: check_b(row, ops))
    # compare_order: swapping the operands of the greater-than compare fails the order literals.
    must_fail('compare_order', lambda: run_b(
        b_ops(fcmp_gt=lambda a, mode, flush: fm.fcmp_gt(a[1], a[0])), only='compare_order'))


def check_variants_agree():
    """Every row not tagged as a variant edge gives the same bits in all three flush variants."""
    for row in LITERALS_B:
        tag, op, args, mode, want, flush = row
        if tag == 'flush_variant_edge' or op in MODE_FREE or op in ('float', 'fmac_double'):
            continue
        for variant in FLUSH_ALL:
            got = OPS_B[op](args, mode, variant)
            assert got == want, 'variant %s differs on %s %s: 0x%08X, expected 0x%08X' % (variant, tag, op, got, want)


def main():
    # Literals: every row agrees with the model, with its own tag in any failure message.
    run_literals(MODEL)
    counts['literals'] += len(LITERALS)

    for bits, expected in CLASSES:
        literal('class 0x%08X' % bits, fm.classify(bits), expected)
    for bits, numerator, denominator in EXACT:
        value = fm.exact(bits)
        literal('exact 0x%08X' % bits, (value.numerator, value.denominator),
                (numerator // _gcd(numerator, denominator), denominator // _gcd(numerator, denominator)))
    for given, want in FPSCR_WRITES:
        literal('fpscr_write 0x%08X' % given, fm.fpscr_write(given), want)
    for value, refused in FPSCR_REFUSED:
        literal('fpscr_refused 0x%08X' % value, fm.fpscr_refused(fm.fpscr_write(value)), refused)
    literal('reset value', fm.FPSCR_RESET, 0x00040001)
    literal('reset value accepted', fm.fpscr_refused(fm.FPSCR_RESET), False)
    for register, fpscr, fr_index, xf_index in BANK_VIEW:
        literal('fr view %d 0x%08X' % (register, fpscr), fm.fr_physical(register, fpscr), fr_index)
        literal('xf view %d 0x%08X' % (register, fpscr), fm.xf_physical(register, fpscr), xf_index)
    # The two banks together always cover all 32 physical registers, once each.
    for fpscr in (0x00040001, 0x00240001):
        literal('banks partition 0x%08X' % fpscr,
                sorted([fm.fr_physical(n, fpscr) for n in range(16)] + [fm.xf_physical(n, fpscr) for n in range(16)]),
                list(range(32)))

    # Pair views. Hand-derived from the bank rule (FR view is bank FR; XD is the other bank) and words n, n+1.
    # FR=0: DR4 is physical 4,5; XD4 is the other bank, physical 20,21. FR=1: DR4 is 20,21; XD4 is 4,5.
    # DR6 (field 6) at FR=0 is 6,7; field 7 selects XD6, physical 22,23. At FR=1 field 6 is 22,23 and field 7 is 6,7.
    for field, fpscr, want in PAIR_VIEWS:
        literal('pair view %d 0x%08X' % (field, fpscr), fm.pair_view(field, fpscr), want)
    literal('dr4 fr0', fm.dr_physical(4, 0x00040001), (4, 5))
    literal('dr4 fr1', fm.dr_physical(4, 0x00240001), (20, 21))
    literal('xd4 fr0', fm.xd_physical(4, 0x00040001), (20, 21))
    literal('xd4 fr1', fm.xd_physical(4, 0x00240001), (4, 5))
    for odd in (1, 3, 15):
        try:
            fm.dr_physical(odd, 0)
            literal('odd dr field %d refused' % odd, True, False)
        except ValueError:
            literal('odd dr field %d refused' % odd, True, True)
    # Pair memory order from the corpus census: the even register holds the lower address word.
    literal('pair order', fm.pair_addresses(0x8C010008), (0x8C010008, 0x8C01000C))
    # Alignment rule: pair only at multiples of 8, single only at multiples of 4.
    for address, pair_ok, single_ok in ((0x8C010000, True, True), (0x8C010004, False, True),
                                        (0x8C010008, True, True), (0x8C010002, False, False)):
        literal('pair aligned 0x%08X' % address, fm.pair_aligned(address), pair_ok)
        literal('single aligned 0x%08X' % address, fm.single_aligned(address), single_ok)
    # Address arithmetic: plus 4 or 8 after the load, minus 4 or 8 before the store, indexed is R0 plus Rx, wrapping.
    literal('post single', fm.post_increment(0x8C010000, False), 0x8C010004)
    literal('post pair', fm.post_increment(0x8C010000, True), 0x8C010008)
    literal('post wrap', fm.post_increment(0xFFFFFFFC, False), 0)
    literal('pre single', fm.pre_decrement(0x8C010010, False), 0x8C01000C)
    literal('pre pair', fm.pre_decrement(0x8C010010, True), 0x8C010008)
    literal('pre wrap', fm.pre_decrement(4, True), 0xFFFFFFFC)
    literal('indexed', fm.indexed_address(0x8C010000, 0x20), 0x8C010020)
    literal('indexed wrap', fm.indexed_address(0xFFFFFFF8, 0x10), 8)
    # The word helper: match OR n<<8 OR m<<4 against the ten words worked out in the plan.
    for match, n, m, want in WORDS:
        literal('assemble 0x%04X' % want, fm.assemble(match, n, m), want)

    # Division, square root, fused multiply-add, conversions, comparisons and bit forms.
    run_b(OPS_B)
    counts['literals'] += len(LITERALS_B)
    literal('FLDI0 constant', fm.FLDI0, 0x00000000)
    literal('FLDI1 constant', fm.FLDI1, 0x3F800000)
    check_variants_agree()
    run_b_controls()

    # Named negative controls.
    # one_ulp: a literal perturbed by one ulp (3.0 - 1.0 expected 0x40000001 instead of 0x40000000) is rejected.
    must_fail('one_ulp', lambda: check_row(('plain', 'sub', 0x40400000, 0x3F800000, RN, 0x40000001, 'after'), MODEL))
    # rounding_mode: the nearest-even result of the first literal checked against the toward-zero expectation.
    must_fail('rounding_mode', lambda: check_row(('divergence', 'add', 0x3F800000, 0x33C00000, RN, 0x3F800000, 'after'), MODEL))
    # mode_swap: a model whose rounding mode argument is swapped fails the divergence literals.
    must_fail('divergence', lambda: run_literals({op: swapped(op) for op in MODEL}, only='divergence'))
    # no_flush: a model that skips input flush fails the denormal literals.
    must_fail('denormal', lambda: run_literals({op: no_input_flush(op) for op in MODEL}, only='denormal'))
    # The flush variants really differ on the edge literal and nowhere else in the table.
    literal('flush variants differ', fm.mul(0x20918E00, 0x1F612000, RN, 'after') != fm.mul(0x20918E00, 0x1F612000, RN, 'before'), True)
    for row in LITERALS:
        tag, op, a, b, mode, want, flush = row
        other = 'before' if flush == 'after' else 'after'
        if tag != 'edge':
            literal('flush independent 0x%08X' % a, MODEL[op](a, b, mode, other), want)

    assert counts['literals'] >= 327 and counts['controls'] >= 10, counts
    print('PASS: float_model literals=%d controls=%d' % (counts['literals'], counts['controls']))


def _gcd(a, b):
    a, b = abs(a), abs(b)
    while b:
        a, b = b, a % b
    return a or 1


if __name__ == '__main__':
    main()
