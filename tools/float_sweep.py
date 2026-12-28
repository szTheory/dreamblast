#!/usr/bin/env python3
"""Seeded, model-only sweep generator for the single-precision forms added after the first float slice.

Standard library only (run as python3 -I). The records and their expected results come from tools/float_model.py
(loaded by path, exact rationals, no host floating type, no fused host operation, no download). The tool writes a plain C
include of one static const table and checks, byte for byte, that a committed include still equals what it generates.

Record layout (seven unsigned values per row): form id, FPSCR rounding mode (0 nearest, 1 toward zero), operands a, b, c,
expected result bits, expected T bit. Form ids and operand roles:
  1 FDIV     a = FRn (dividend), b = FRm (divisor); result is the new FRn
  2 FCMP/EQ  a = FRn, b = FRm; T is the result, the result bits are 0
  3 FCMP/GT  a = FRn (left operand), b = FRm; T is the result, the result bits are 0
  4 FSQRT    a = FRn; result is the new FRn
  5 FTRC     a = FRm; result is the new FPUL
  6 FNEG     a = FRn; result is the new FRn
  7 FABS     a = FRn; result is the new FRn
  8 FMAC     a = FR0, b = FRm, c = FRn; result is the new FRn
  9 FLOAT    a = the FPUL integer; result is the new FRn
Unused operands are 0. The flush reading of a result below the minimum normal is the grid rule: round on the multiples of
2^-149, then flush a result that is still denormal. The mode column is 0 for the forms that ignore the mode (FCMP, FTRC,
FNEG, FABS) so each of those appears once.

Operand sets: a boundary set of 22 encodings (signed zeros, smallest and largest denormals, smallest normal, one, one plus
one ulp, two, three, one half, the nearest encodings of one third, the largest finite value, both infinities, the
canonical NaN, two other NaN patterns), crossed in all pairs for FDIV (both modes), FCMP/EQ and FCMP/GT; single operands
of the boundary set for FSQRT (both modes), FTRC, FNEG and FABS; a reduced boundary set of 8 crossed in all triples for
FMAC (both modes); integer boundary values for FLOAT (both modes).

Pseudo-random part: a linear congruential generator x' = (1664525 * x + 1013904223) mod 2^32 with seed 0x20202020. One
32-bit draw uses the high 16 bits of two consecutive outputs (high word first). Each form gets three classes of operands,
each with the counts in RANDOM_COUNTS: full-range bit patterns, operands whose exponent field lies within 8 of the bias,
and (for FDIV, FSQRT and FMAC) operands placed with tiny exponents. For FDIV and FMAC the result lands near the
minimum normal. For FSQRT it does not: the root of a tiny normal is near 2^-63, so that class holds tiny-normal operands
and does not reach the flush edge (a square root of a normal operand is never denormal). The generator state is never
reseeded, so the order of the classes and forms below is part of the definition.

The whole include stays at or below 256 KiB (the check asserts it)."""
import argparse
import importlib.util
from pathlib import Path
import sys

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
MAX_BYTES = 256 * 1024
SEED = 0x20202020
LCG_A, LCG_C = 1664525, 1013904223
FORMS = {'FDIV': 1, 'FCMP/EQ': 2, 'FCMP/GT': 3, 'FSQRT': 4, 'FTRC': 5, 'FNEG': 6, 'FABS': 7, 'FMAC': 8, 'FLOAT': 9}
# Random operands per class: (full range, near the bias, tiny exponents; the result is near the minimum normal for
# FDIV and FMAC only).
RANDOM_COUNTS = {'FDIV': (24, 24, 24), 'FCMP/EQ': (24, 24, 0), 'FCMP/GT': (24, 24, 0), 'FSQRT': (24, 24, 16),
                 'FTRC': (24, 24, 0), 'FNEG': (12, 12, 0), 'FABS': (12, 12, 0), 'FMAC': (24, 24, 24), 'FLOAT': (24, 24, 0)}
BOUNDARY = (0x00000000, 0x80000000, 0x00000001, 0x80000001, 0x007FFFFF, 0x00800000, 0x80800000, 0x3F800000, 0xBF800000,
            0x3F800001, 0x40000000, 0x40400000, 0x3F000000, 0x3EAAAAAA, 0x3EAAAAAB, 0x7F7FFFFF, 0x7F800000, 0xFF800000,
            0x7FBFFFFF, 0x7FC00000, 0x7F800001, 0x7FC12345)
REDUCED = (0x00000000, 0x80000000, 0x00800000, 0x3F800000, 0xBF800000, 0x3F800001, 0x7F7FFFFF, 0x7F800000)
INTEGERS = (0x00000000, 0x00000001, 0xFFFFFFFF, 0x00FFFFFF, 0x01000000, 0x01000001, 0x01000002, 0x01000003, 0xFEFFFFFF,
            0x7FFFFFFF, 0x80000000, 0x80000001, 0x7FFFFF80, 0x7FFFFFC0)
FLUSH = 'grid'


def load_model():
    spec = importlib.util.spec_from_file_location('float_model', ROOT / 'tools/float_model.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Random:
    def __init__(self):
        self.state = SEED

    def step(self):
        self.state = (LCG_A * self.state + LCG_C) & 0xFFFFFFFF
        return self.state >> 16

    def word(self):
        high = self.step()
        return (high << 16) | self.step()

    def below(self, bound):
        return self.word() % bound


def near_bias(rng):
    word = rng.word()
    exponent = 127 + (rng.below(17) - 8)
    return (word & 0x807FFFFF) | (exponent << 23)


def with_exponent(rng, low, high):
    word = rng.word()
    exponent = low + rng.below(high - low + 1)
    return (word & 0x807FFFFF) | (exponent << 23)


def records(model):
    mul_add = getattr(model, 'fm' + 'ac')
    out = []

    def add(form, mode, a, b, c, result, t):
        out.append((FORMS[form], mode, a, b, c, result, t))

    for mode in (0, 1):
        for a in BOUNDARY:
            for b in BOUNDARY:
                add('FDIV', mode, a, b, 0, model.div(a, b, mode, FLUSH), 0)
    for a in BOUNDARY:
        for b in BOUNDARY:
            add('FCMP/EQ', 0, a, b, 0, 0, model.fcmp_eq(a, b))
    for a in BOUNDARY:
        for b in BOUNDARY:
            add('FCMP/GT', 0, a, b, 0, 0, model.fcmp_gt(a, b))
    for mode in (0, 1):
        for a in BOUNDARY:
            add('FSQRT', mode, a, 0, 0, model.sqrt(a, mode, FLUSH), 0)
    for a in BOUNDARY:
        add('FTRC', 0, a, 0, 0, model.ftrc(a), 0)
    for a in BOUNDARY:
        add('FNEG', 0, a, 0, 0, model.fneg(a), 0)
    for a in BOUNDARY:
        add('FABS', 0, a, 0, 0, model.fabs(a), 0)
    for mode in (0, 1):
        for a in REDUCED:
            for b in REDUCED:
                for c in REDUCED:
                    add('FMAC', mode, a, b, c, mul_add(a, b, c, mode, FLUSH), 0)
    for mode in (0, 1):
        for value in INTEGERS:
            add('FLOAT', mode, value, 0, 0, model.from_int(value, mode), 0)

    rng = Random()
    for form in ('FDIV', 'FCMP/EQ', 'FCMP/GT', 'FSQRT', 'FTRC', 'FNEG', 'FABS', 'FMAC', 'FLOAT'):
        full, unity, low = RANDOM_COUNTS[form]
        for klass, count in enumerate((full, unity, low)):
            for _ in range(count):
                if form == 'FLOAT':
                    value = rng.word() if klass == 0 else rng.word() >> rng.below(32)
                    for mode in (0, 1):
                        add(form, mode, value, 0, 0, model.from_int(value, mode), 0)
                    continue
                if klass == 0:
                    a, b, c = rng.word(), rng.word(), rng.word()
                elif klass == 1:
                    a, b, c = near_bias(rng), near_bias(rng), near_bias(rng)
                elif form == 'FDIV':
                    a, b, c = with_exponent(rng, 1, 3), with_exponent(rng, 126, 128), 0
                elif form == 'FSQRT':
                    a, b, c = with_exponent(rng, 1, 3) & 0x7FFFFFFF, 0, 0
                else:
                    a, b, c = with_exponent(rng, 1, 3), with_exponent(rng, 126, 128), with_exponent(rng, 1, 3)
                if form == 'FDIV':
                    for mode in (0, 1):
                        add(form, mode, a, b, 0, model.div(a, b, mode, FLUSH), 0)
                elif form == 'FCMP/EQ':
                    add(form, 0, a, b, 0, 0, model.fcmp_eq(a, b))
                elif form == 'FCMP/GT':
                    add(form, 0, a, b, 0, 0, model.fcmp_gt(a, b))
                elif form == 'FSQRT':
                    for mode in (0, 1):
                        add(form, mode, a, 0, 0, model.sqrt(a, mode, FLUSH), 0)
                elif form == 'FTRC':
                    add(form, 0, a, 0, 0, model.ftrc(a), 0)
                elif form == 'FNEG':
                    add(form, 0, a, 0, 0, model.fneg(a), 0)
                elif form == 'FABS':
                    add(form, 0, a, 0, 0, model.fabs(a), 0)
                else:
                    for mode in (0, 1):
                        add(form, mode, a, b, c, mul_add(a, b, c, mode, FLUSH), 0)
    return out


def render(items):
    lines = ['/* Generated by tools/float_sweep.py; regenerate rather than edit. */',
             '/* Row: form, rounding mode, a, b, c, expected result bits, expected T. */']
    for name, number in FORMS.items():
        lines.append('#define FLOAT_SWEEP_FORM_%s %d' % (name.replace('/', '_'), number))
    lines.append('#define FLOAT_SWEEP_COUNT %d' % len(items))
    lines.append('static const unsigned long float_sweep_table[FLOAT_SWEEP_COUNT][7] = {')
    for form, mode, a, b, c, result, t in items:
        lines.append('{%d,%d,0x%08X,0x%08X,0x%08X,0x%08X,%d},' % (form, mode, a, b, c, result, t))
    lines.append('};')
    return ('\n'.join(lines) + '\n').encode('ascii')


def generate():
    items = records(load_model())
    data = render(items)
    assert len(data) <= MAX_BYTES, 'the generated sweep is over its 256 KiB bound: %d bytes' % len(data)
    return data, len(items)


def read_bounded(path):
    """The committed include as bytes, read through at most MAX_BYTES plus one byte; a larger file is refused before any comparison."""
    with open(path, 'rb') as stream:
        data = stream.read(MAX_BYTES + 1)
    assert len(data) <= MAX_BYTES, 'sweep: the include is over its 256 KiB bound'
    return data


def check_bytes(committed, data=None, count=None):
    if data is None:
        data, count = generate()
    assert committed == data, 'sweep: the committed include differs from the regenerated bytes'
    assert len(committed) <= MAX_BYTES, 'sweep: the include is over its 256 KiB bound'
    return count, len(committed)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--write')
    group.add_argument('--check')
    options = parser.parse_args()
    data, count = generate()
    if options.write:
        Path(options.write).write_bytes(data)
        print('WROTE: float_sweep records=%d bytes=%d' % (count, len(data)))
        return 0
    try:
        committed = read_bounded(options.check)
        count, size = check_bytes(committed, data, count)
    except AssertionError as error:
        print('FAIL: float_sweep %s' % error)
        return 1
    print('PASS: float_sweep records=%d bytes=%d' % (count, size))
    return 0


if __name__ == '__main__':
    sys.exit(main())
