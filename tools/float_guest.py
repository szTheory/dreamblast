#!/usr/bin/env python3
"""One original single-precision C guest, built with its own float flags and admitted against the scene decode set.

Expected float bits and tile colours come from tools/float_model.py only, never from a Core or from running the guest.
The integer guests' flags and the toolchain lock are untouched: FLOAT_FLAGS is a separate constant."""
import argparse
import hashlib
import importlib.util
import json
import math
import os
import re
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def load(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    sys.modules.setdefault(name, module)
    spec.loader.exec_module(module)
    return module


common = load('compiled_artifact', 'tools/compiled_artifact.py')
model = load('float_model', 'tools/float_model.py')
paced = load('paced_guest', 'tools/paced_guest.py')
vectors = load('vectors', 'tools/vectors.py')

FIXTURE = ROOT / 'tests/fixtures/sh4/compiled_float.json'
LITERALS = ROOT / 'tests/fixtures/sh4/float_literals.json'
SOURCE = ROOT / 'tests/fixtures/sh4/compiled_float.c'
LINKER = ROOT / 'tests/fixtures/sh4/compiled_float.ld'
PINS = ROOT / 'tests/fixtures/sh4/float_pins.json'
BREADTH_PINS = ROOT / 'tests/fixtures/sh4/float_breadth_pins.json'
CORE_TABLE = ROOT / 'src/db_cpu.c'
RECIPES = ('tools/float_guest.py', 'tools/paced_guest.py', 'tools/compiled_artifact.py',
           'tools/compiled_guest.py', 'tools/sh4-toolchain.json')
SOURCES = ('tests/fixtures/sh4/compiled_float.c', 'tests/fixtures/sh4/compiled_float.ld', 'tests/consumer/float.c')
SCRATCH = 'build-phase19'
OWNER = {'schema': 1, 'owner': 'tools/float_guest.py'}
FIXTURE_ID = 'dreamblast-original-compiled-float-v1'
LITERALS_ID = 'dreamblast-sh4-float-literals-v1'
FLOAT_FLAGS = ['-std=c17', '-m4-single-only', '-ml', '-ffreestanding', '-fno-builtin', '-fno-math-errno',
               '-ffp-contract=off', '-frounding-math', '-fno-common', '-fno-stack-protector', '-fno-pic', '-fno-pie',
               '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-Os']
LOAD = 0x8c010000
BSS = 0x8c020000
COMPLETION = 0x8c030000
COMPLETION_VALUE = 0xc0170001
RESULT_BASE = 0x8c030010
FRAME_BASE = 0xa5000000
ROW_PIXELS = 320
TILE = 16
FPSCR_NEAREST = 0x00040000
FPSCR_ZERO = 0x00040001
# Operand words chosen by a search over the model (see the derivation notes written into the literals file).
ADD_A, ADD_B, MUL_C, MUL_D = 0x3fdc167e, 0x338427df, 0x3fe51c2c, 0x3faa96f5
ROUNDING_PHASES = 3
# Static count of the preamble plus the 16 by 16 tile loops, doubled and rounded up to a power of two.
RETIRED_BOUND = 16384
# Retired instructions of the reviewed image from reset to the completion word, as the consumer's one-instruction baseline
# counts them; pinned here, in the oracle and in the consumer, so a drift of the guest's path length is refused.
EXPECTED_RETIRED = 4710
# Ordered result rows: address = RESULT_BASE + 4 x row index. The first six rows are the first guest's words, unchanged.
# Execution order: nearest (rows 0 to 2), toward zero (rows 3 to 10), nearest again (rows 11 to 20).
RESULT_TABLE = (('nearest', 'add'), ('nearest', 'sub'), ('nearest', 'mul'),
                ('toward_zero', 'add'), ('toward_zero', 'sub'), ('toward_zero', 'mul'),
                ('toward_zero', 'div'), ('toward_zero', 'sqrt'), ('toward_zero', 'fmac'), ('toward_zero', 'float'),
                ('toward_zero', 'contraction'),
                ('nearest', 'div'), ('nearest', 'sqrt'), ('nearest', 'fmac'), ('nearest', 'float'), ('nearest', 'contraction'),
                ('nearest', 'ftrc'), ('nearest', 'fneg'), ('nearest', 'fabs'), ('nearest', 'compare'), ('nearest', 'bits'))
PHASE_MODE = {'nearest': 0, 'toward_zero': 1}
PHASE_FPSCR = {'nearest': FPSCR_NEAREST, 'toward_zero': FPSCR_ZERO}
# Deterministic operand search: a fixed linear congruential sequence (Numerical Recipes constants), one stream per form.
LCG_SEED, LCG_MULTIPLIER, LCG_INCREMENT, STREAM_STEP = 0x2545F491, 1664525, 1013904223, 0x9E3779B1
SEARCH_LIMIT = 100000
EXPONENT_BASE, EXPONENT_SPAN = 127, 4  # operands in [1, 16): bounded, always normal
TRUNC_EXPONENT_BASE, TRUNC_EXPONENT_SPAN = 137, 4  # magnitudes in [1024, 16384) for the truncate operand
FLOAT_INTEGER = 0x01000003  # above 2^24, so the conversion rounds
ZERO_WORD, ONE_WORD = 0x00000000, 0x3f800000  # integer-valued data words compared with 0.0f and 1.0f
COMPARE_BITS = ('x==x', 'x==y', 'x>y', 'y>x', 'zero==0.0f', 'one==1.0f')
SEARCH_FORMS = ('div', 'sqrt', 'fmac', 'contraction', 'ftrc', 'fneg', 'fabs', 'bits', 'compare')
# Forms outside this phase: double convert, sine/cosine, reciprocal square root, inner product and transform.
LATER_FLOAT = ((0xF0FF, 0xF0AD), (0xF0FF, 0xF0BD), (0xF0FF, 0xF07D), (0xF1FF, 0xF0FD), (0xF0FF, 0xF0ED), (0xF3FF, 0xF1FD))


def hex32(value):
    return '0x%08x' % value


def row_name(row):
    return row[0] + '.' + row[1]


def row_address(index):
    return RESULT_BASE + 4 * index


def modes_agree(function, arguments, mode):
    """The result under every model flush variant, which must agree for the operands to be usable."""
    values = {function(*arguments, mode, flush) for flush in model.FLUSH_VARIANTS}
    return values.pop() if len(values) == 1 else None


def normal(bits):
    return model.classify(bits) == 'normal'


def lcg_words(stream):
    state = (LCG_SEED ^ (stream * STREAM_STEP)) & 0xffffffff
    while True:
        state = (state * LCG_MULTIPLIER + LCG_INCREMENT) & 0xffffffff
        yield state


def operand_word(draw, base=EXPONENT_BASE, span=EXPONENT_SPAN):
    return ((base + (draw >> 30) % span) << 23) | ((draw >> 5) & 0x7fffff)


def halves_ok(words):
    """Low halfwords nonzero, pairwise different and at least 0x1000, so a stored word shows its operand."""
    halves = [w & 0xffff for w in words]
    return len(set(halves)) == len(halves) and min(halves) >= 0x1000


def two_modes(function, arguments):
    """(nearest, toward zero) results when every flush variant agrees and both are normal, else None."""
    nearest, zero = modes_agree(function, arguments, 0), modes_agree(function, arguments, 1)
    if nearest is None or zero is None or not normal(nearest) or not normal(zero):
        return None
    return nearest, zero


def unfused(p, q, r, mode, flush='after'):
    return model.add(model.mul(p, q, mode, flush), r, mode, flush)


def candidate(name, draws):
    """One candidate operand tuple of the form, or None when its predicates fail."""
    if name == 'div':
        pair = (operand_word(next(draws)), operand_word(next(draws)))
        modes = two_modes(model.div, pair)
        return pair if halves_ok(pair) and modes and modes[0] != modes[1] else None
    if name == 'sqrt':
        value = (operand_word(next(draws)),)
        modes = two_modes(model.sqrt, value)
        return value if halves_ok(value) and modes and modes[0] != modes[1] else None
    if name in ('fmac', 'contraction'):
        a, b = operand_word(next(draws)), operand_word(next(draws))
        c = operand_word(next(draws)) ^ ((next(draws) >> 31) << 31)
        triple = (a, b, c)
        reference = model.fmac_double if name == 'fmac' else unfused
        pairs = [two_modes(model.fmac, triple), two_modes(reference, triple)]
        if not halves_ok(triple) or None in pairs:
            return None
        both_differ = all(pairs[0][m] != pairs[1][m] for m in (0, 1))
        return triple if both_differ and pairs[0][0] != pairs[0][1] and pairs[1][0] != pairs[1][1] else None
    if name == 'ftrc':
        value = operand_word(next(draws), TRUNC_EXPONENT_BASE, TRUNC_EXPONENT_SPAN) | model.SIGN
        exponent = ((value >> 23) & 0xff) - 127
        fractional = value & ((1 << (23 - exponent)) - 1)
        return (value,) if halves_ok((value,)) and fractional != 0 and normal(value) else None
    if name in ('fneg', 'fabs', 'bits'):
        value = operand_word(next(draws))
        if name == 'fabs':
            value |= model.SIGN
        return (value,) if halves_ok((value,)) else None
    if name == 'compare':
        x, y = operand_word(next(draws)), operand_word(next(draws))
        x, y = max(x, y), min(x, y)
        return (x, y) if x != y and halves_ok((x, y)) and model.fcmp_gt(x, y) == 1 else None
    raise common.Refusal('invalid_metadata: unknown search form ' + name)


def select_operands():
    """Pure deterministic search: for each form the first candidate of its own stream that satisfies the form's predicates
    (rounding sensitive forms: nearest and toward zero results differ, normal and equal across the flush variants; the
    fused forms: also different from the unfused two-rounding result in both modes)."""
    chosen = {}
    for stream, name in enumerate(SEARCH_FORMS):
        draws = lcg_words(stream)
        for _ in range(SEARCH_LIMIT):
            found = candidate(name, draws)
            if found is not None:
                chosen[name] = found
                break
        else:
            raise common.Refusal('invalid_metadata: operand search found nothing for ' + name)
    assert model.from_int(FLOAT_INTEGER, 0) != model.from_int(FLOAT_INTEGER, 1)
    return chosen


_SELECTED = {}


def operands_for(name):
    if name == 'mul':
        return (MUL_C, MUL_D)
    if name in ('add', 'sub'):
        return (ADD_A, ADD_B)
    if name == 'float':
        return (FLOAT_INTEGER,)
    if not _SELECTED:
        _SELECTED.update(select_operands())
    return _SELECTED[name]


def operand_words():
    """The guest operand table in image order (the source indexes it): add pair, multiply pair, divide pair, square root,
    fused triple, unfused triple, truncate, negate, absolute value, bit round trip, compare pair, zero, one; the conversion
    integer is the last entry and a separate word in the source."""
    return [ADD_A, ADD_B, MUL_C, MUL_D, *operands_for('div'), *operands_for('sqrt'), *operands_for('fmac'),
            *operands_for('contraction'), *operands_for('ftrc'), *operands_for('fneg'),
            *operands_for('fabs'), *operands_for('bits'), *operands_for('compare'), ZERO_WORD, ONE_WORD, FLOAT_INTEGER]


def compare_word(x, y):
    parts = (model.fcmp_eq(x, x), model.fcmp_eq(x, y), model.fcmp_gt(x, y), model.fcmp_gt(y, x),
             model.fcmp_eq(ZERO_WORD, 0x00000000), model.fcmp_eq(ONE_WORD, 0x3f800000))
    return sum(bit << index for index, bit in enumerate(parts))


def operation(name, operands, mode):
    if name in ('add', 'sub', 'mul', 'div'):
        return {'add': model.add, 'sub': model.sub, 'mul': model.mul, 'div': model.div}[name](*operands, mode)
    if name == 'sqrt':
        return model.sqrt(operands[0], mode)
    if name == 'fmac':
        return model.fmac(*operands, mode)
    if name == 'contraction':
        return unfused(*operands, mode)
    if name == 'float':
        return model.from_int(operands[0], mode)
    if name == 'ftrc':
        return model.ftrc(operands[0])
    if name == 'fneg':
        return model.fneg(operands[0])
    if name == 'fabs':
        return model.fabs(operands[0])
    if name == 'bits':
        return operands[0]
    if name == 'compare':
        return compare_word(*operands)
    raise common.Refusal('invalid_metadata: unknown result ' + name)


def result_values():
    return {row: operation(row[1], operands_for(row[1]), PHASE_MODE[row[0]]) for row in RESULT_TABLE}


def build_literals():
    values = result_values()
    layout = {row_name(row): row_address(index) for index, row in enumerate(RESULT_TABLE)}
    phases = []
    for phase in PHASE_MODE:
        rows = [row for row in RESULT_TABLE if row[0] == phase]
        phases.append({'phase': phase, 'fpscr': hex32(PHASE_FPSCR[phase]),
                       'results': {row[1]: {'address': hex32(layout[row_name(row)]), 'bits': hex32(values[row]),
                                            'operands': [hex32(v) for v in operands_for(row[1])]} for row in rows}})
    differing = [{'op': name, 'operands': [hex32(v) for v in operands_for(name)],
                  'toward_zero': hex32(operation(name, operands_for(name), 1)),
                  'nearest': hex32(operation(name, operands_for(name), 0))}
                 for name in ('add', 'mul', 'div', 'sqrt', 'fmac', 'float', 'contraction')]
    tile_sources = (('nearest', 'add'), ('nearest', 'mul'), ('toward_zero', 'add'), ('toward_zero', 'mul'))
    tiles = []
    for index, row in enumerate(tile_sources):
        colour = values[row] & 0xffff
        tiles.append({'x': TILE * index, 'y': 0, 'size': TILE, 'source': row_name(row),
                      'source_address': hex32(layout[row_name(row)]), 'half': 'low',
                      'rgb565': '0x%04x' % colour})
    colours = [int(t['rgb565'], 16) for t in tiles]
    assert all(c != 0 for c in colours) and len(set(colours)) == 4
    assert all(d['toward_zero'] != d['nearest'] for d in differing)
    oracle = {'rounding_phases': ROUNDING_PHASES, 'fpscr_phase_values': [hex32(FPSCR_NEAREST), hex32(FPSCR_ZERO), hex32(FPSCR_NEAREST)],
              'tile_size': TILE, 'frame_base': hex32(FRAME_BASE), 'row_pixels': ROW_PIXELS,
              'background_rgb565': '0x0000', 'tiles': tiles, 'results': phases,
              'completion_address': hex32(COMPLETION), 'completion_value': hex32(COMPLETION_VALUE),
              'max_retired': RETIRED_BOUND, 'retired': EXPECTED_RETIRED}
    return {
        'schema': 1, 'fixture_id': LITERALS_ID,
        'generated_by': 'tools/float_guest.py literals from tools/float_model.py (exact rational reference)',
        'differing_pairs': differing, 'oracle': oracle,
        'derivation': {
            'operands': 'chosen by a deterministic search over the model for operands whose results differ between '
                        'round to nearest and round toward zero, whose low halfwords are nonzero, pairwise different and at least 0x1000',
            'results': 'each result is the model output for the stated operands, mode and flush after rounding, never read from a Core',
            'tiles': 'each tile colour is the low halfword (the first two bytes in the little-endian store) of the named stored result, '
                     'so the guest needs no float-to-integer conversion',
            'fpscr': 'H\'00040000 is round to nearest with denormal flush and H\'00040001 is round toward zero with denormal flush',
            'max_retired': 'a preamble of at most 217 listing words (offsets 0x000 to 0x1b0, including the conditional compare path) '
                           'plus four tile loops of 16 rows by 16 pixels at 4 instructions per pixel and about 6 per row, 4 x 16 x 70 = 4480, '
                           'so about 4700 in all; the consumer counts exactly 4710 and the oracle pins that count; doubled about 9400, '
                           'rounded up to the power of two 16384, which is therefore kept as the bound',
            'retired': 'the number of retired instructions from reset until the completion word shows, counted by stepping the reviewed '
                       'image one instruction at a time; a change of the guest path length must change this pin on purpose'}}


def literals_text():
    return json.dumps(build_literals(), indent=2) + '\n'


def source_operands():
    text = SOURCE.read_text()
    table, rest = re.split(r'operands\[\d+\]', text, 1)[1].split('};', 1)
    found = [int(m, 16) for m in re.findall(r'0x([0-9a-f]{8})U', table)]
    return found + [int(m, 16) for m in re.findall(r'integer_operand = 0x([0-9a-f]{8})U', rest)]


def literals(check):
    expected = literals_text()
    if check:
        if not LITERALS.exists() or LITERALS.read_text() != expected:
            print('semantic_mismatch: float_literals.json differs from the model', file=sys.stderr)
            return 1
        if source_operands() != operand_words():
            print('semantic_mismatch: guest operand table differs from the literals', file=sys.stderr)
            return 1
        print('PASS: float literals match the model')
        return 0
    LITERALS.write_text(expected)
    print('wrote ' + str(LITERALS.relative_to(ROOT)))
    return 0


# ---- scene decode set --------------------------------------------------------------------------------
def scene_words():
    """Coupling (read only): the scene decode set is read from the row table of src/db_cpu.c through the same row parser as
    tools/vectors.py decode_rows, with every DB_OP_FPU row skipped, so the result does not depend on the float rows of the
    Core. A Core change to the row-table shape must update that parser. The pinned float rows come only from float_pins.json and float_breadth_pins.json."""
    rows = vectors.decode_rows(CORE_TABLE.read_text(), 'core')
    words = set()
    for row in rows:
        if 'DB_ROW_SCENE' in row['profiles'] and row['op'] != 'DB_OP_FPU':
            words.update(vectors.decode_row_words(row))
    return words | pinned_float_words() | pinned_float_words(BREADTH_PINS)


def pinned_float_words(path=PINS):
    pins = json.loads(path.read_text())
    words = set()
    for row in pins['rows']:
        words.update(vectors.decode_row_words({'mask': int(row['mask'], 16), 'match': int(row['match'], 16)}))
    return words


def later_float(word):
    return any((word & mask) == value for mask, value in LATER_FLOAT)


def call_or_sleep(word):
    return (word == 0x001B or (word & 0xF0FF) == 0x400B or (word & 0xF0FF) == 0x4022 or (word & 0xF0FF) == 0x0003
            or (word & 0xF000) == 0xB000 or (word & 0xF0FF) == 0x002A)


def check_words(words, allowed):
    """Every word must be a call-free, sleep-free form of this phase that the scene profile decodes."""
    for word in words:
        if call_or_sleep(word):
            raise common.Refusal('invalid_metadata: call, link-register save or sleep reachable: 0x%04x' % word)
        if later_float(word):
            raise common.Refusal('invalid_metadata: later-phase float form reachable: 0x%04x' % word)
        if word not in allowed:
            raise common.Refusal('invalid_metadata: word 0x%04x is not decoded in the scene profile' % word)


# The sixteen single-precision forms the image must contain, as (name, mask, match) word classes.
FORMS = (('FADD', 0xF00F, 0xF000), ('FSUB', 0xF00F, 0xF001), ('FMUL', 0xF00F, 0xF002), ('FDIV', 0xF00F, 0xF003),
         ('FCMP/EQ', 0xF00F, 0xF004), ('FCMP/GT', 0xF00F, 0xF005), ('FMAC', 0xF00F, 0xF00E), ('FSTS', 0xF0FF, 0xF00D),
         ('FLDS', 0xF0FF, 0xF01D), ('FLOAT', 0xF0FF, 0xF02D), ('FTRC', 0xF0FF, 0xF03D), ('FNEG', 0xF0FF, 0xF04D),
         ('FABS', 0xF0FF, 0xF05D), ('FSQRT', 0xF0FF, 0xF06D), ('FLDI0', 0xF0FF, 0xF08D), ('FLDI1', 0xF0FF, 0xF09D))
# Float register load or store and the status register load must also be present.
SUPPORT_FORMS = (('FMOV.S load', 0xF00F, 0xF008), ('FMOV.S store', 0xF00F, 0xF00A), ('LDS FPSCR', 0xF0FF, 0x406A))


def check_forms(words):
    """Every form of the guest must appear among the reachable words, by word class."""
    for name, mask, match in FORMS + SUPPORT_FORMS:
        if not any((word & mask) == match for word in words):
            raise common.Refusal('invalid_metadata: missing_form ' + name)


FMAC_FORM = (0xF00F, 0xF00E)


def fmac_words(words):
    return sum(1 for word in words if (word & FMAC_FORM[0]) == FMAC_FORM[1])


def fused_calls(text):
    """Fused multiply-add calls the source executes: calls outside the ROUNDED_FORMS macro, plus the calls inside it once per use."""
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    match = re.search(r'^#define ROUNDED_FORMS\b(?:\\\n|[^\n])*', text, re.M)
    if match is None:
        raise common.Refusal('invalid_metadata: macro not found')
    macro = match.group(0)
    outside = text.replace(macro, '')
    uses = len(re.findall(r'\bROUNDED_FORMS\(', outside))
    return outside.count('__builtin_fmaf(') + macro.count('__builtin_fmaf(') * uses


def check_fused(words, source_text):
    """The image holds exactly as many multiply-add words as the source has fused calls, so nothing was contracted."""
    if fmac_words(words) != fused_calls(source_text):
        raise common.Refusal('invalid_metadata: contracted multiply-add: ' + str(fmac_words(words)) + ' words for '
                             + str(fused_calls(source_text)) + ' fused calls')


def check_image(data, reviewed, allowed=None):
    image = reviewed['image']
    if len(data) != image['bytes']:
        raise common.Refusal('invalid_metadata: image size')
    try:
        words = paced.reachable_words(data, image['load'], (image['entry'],))
    except IndexError as error:
        raise common.Refusal('invalid_metadata: code leaves the image') from error
    check_words(words, scene_words() if allowed is None else allowed)
    check_forms(words)
    check_fused(words, SOURCE.read_text())
    return words


# ---- workspace, fixture, build, admit ----------------------------------------------------------------
def workspace(value):
    p = Path(value)
    p = p if p.is_absolute() else ROOT / p
    if p.is_symlink() or p.resolve().parent != ROOT or p.name != SCRATCH:
        raise common.Refusal('invalid_metadata: float scratch containment')
    p = p.resolve()
    marker = p / '.float-owner.json'
    if not p.exists():
        p.mkdir()
        common.write(marker, OWNER)
    if common.strict(marker) != OWNER:
        raise common.Refusal('invalid_metadata: float ownership')
    return p


def fixture():
    data = common.strict(FIXTURE)
    common.exact_keys(data, ('schema', 'fixture_id', 'profile', 'source_sha256', 'image', 'oracle', 'flags', 'rights',
                             'reference', 'instruction_evidence'))
    if (type(data['schema']) is not int or data['schema'] != 1 or data['fixture_id'] != FIXTURE_ID
            or data['profile'] != 'dreamcast-direct-load-scene' or data['rights'] != common.RIGHTS):
        raise common.Refusal('invalid_metadata: float identity/rights')
    if data['source_sha256'] != {p: common.sha(ROOT / p, 1024 * 1024) for p in SOURCES}:
        raise common.Refusal('identity_mismatch: float source')
    if data['flags'] != FLOAT_FLAGS:
        raise common.Refusal('identity_mismatch: float flags')
    image = data['image']
    common.exact_keys(image, ('bytes', 'sha256', 'load', 'entry', 'bss_start', 'bss_end'))
    if (any(type(image[k]) is not int for k in ('bytes', 'load', 'entry', 'bss_start', 'bss_end')) or image['bytes'] & 1
            or not 16 <= image['bytes'] <= 65536 or image['load'] != LOAD or image['entry'] != LOAD
            or image['bss_start'] != BSS or image['bss_end'] != BSS
            or not isinstance(image['sha256'], str) or re.fullmatch('[0-9a-f]{64}', image['sha256']) is None):
        raise common.Refusal('invalid_metadata: float image bounds')
    if data['oracle'] != json.loads(literals_text())['oracle']:
        raise common.Refusal('semantic_mismatch: fixture oracle differs from the model literals')
    return data


def expected_symbols(reviewed):
    image = reviewed['image']
    return {'_guest_entry': image['entry'], '__image_start': image['load'], '__image_end': image['load'] + image['bytes'],
            '__bss_start': image['bss_start'], '__bss_end': image['bss_end']}


def build(root, toolchain, timeout=60):
    with common.staged_output(root) as guest:
        build_stage(root, toolchain, guest, timeout)
    admit(root, toolchain, timeout=timeout)
    print('PASS: original float C guest built; bytes=' + str(fixture()['image']['bytes']))


def build_stage(root, toolchain, guest, timeout):
    reviewed = fixture()
    before = common.tool_id(toolchain, timeout)
    start = time.perf_counter()
    tools = toolchain / 'prefix/bin'
    common.checked([tools / 'sh-elf-gcc', *FLOAT_FLAGS, '-nostdlib', '-nostartfiles', '-nodefaultlibs',
                    '-Wl,--no-undefined', '-Wl,-T,' + str(LINKER), '-Wl,-Map,' + str(guest / 'guest.map'),
                    SOURCE, '-o', guest / 'guest.elf'], timeout)
    common.checked([tools / 'sh-elf-objcopy', '-O', 'binary', guest / 'guest.elf', guest / 'guest.bin'], timeout)
    (guest / 'guest.dis').write_text(common.checked([tools / 'sh-elf-objdump', '-d', guest / 'guest.elf'], timeout))
    (guest / 'guest.sections').write_text(common.checked([tools / 'sh-elf-readelf', '-SW', guest / 'guest.elf'], timeout))
    symbols = common.checked([tools / 'sh-elf-nm', '-n', guest / 'guest.elf'], timeout)
    (guest / 'guest.symbols').write_text(symbols)
    if common.checked([tools / 'sh-elf-nm', '-u', guest / 'guest.elf'], timeout).strip():
        raise common.Refusal('invalid_metadata: linked helper')
    actual = {m.group(2): int(m.group(1), 16) for m in re.finditer(r'^([0-9a-fA-F]+)\s+\w\s+(\S+)\s*$', symbols, re.M)}
    if any(actual.get(k) != v for k, v in expected_symbols(reviewed).items()):
        raise common.Refusal('invalid_metadata: link bounds')
    if common.sha(guest / 'guest.bin', 65536) != reviewed['image']['sha256']:
        raise common.Refusal('identity_mismatch: reviewed image')
    check_image(common.bounded(guest / 'guest.bin', 65536), reviewed)
    if before != common.tool_id(toolchain, timeout):
        raise common.Refusal('identity_mismatch: tools changed while building')
    manifest = {'schema': 1, 'fixture_sha256': common.sha(FIXTURE), 'sources': reviewed['source_sha256'],
                'recipes': {p: common.sha(ROOT / p) for p in RECIPES}, 'tools': before, 'flags': FLOAT_FLAGS,
                'profile': reviewed['profile'], 'image': reviewed['image'], 'rights': common.RIGHTS,
                'runtime_objects': [], 'symbols': expected_symbols(reviewed),
                'artifacts': {p: common.sha(guest / p) for p in common.FILES},
                'build_seconds': time.perf_counter() - start}
    common.write(guest / 'manifest.json', manifest)


def search():
    for name in SEARCH_FORMS:
        print(name + ' ' + ' '.join(hex32(v) for v in operands_for(name)))
    return 0


def pin(toolchain, timeout=60):
    """Compiles the source in a private temporary directory with FLOAT_FLAGS and the build link command, then rewrites only the
    fixture fields that follow from it: source hashes, image (bytes, sha256 and the fixed layout words), oracle and flags."""
    tools = toolchain / 'prefix/bin'
    with tempfile.TemporaryDirectory(prefix='.float-pin-') as temporary:
        directory = Path(temporary)
        common.checked([tools / 'sh-elf-gcc', *FLOAT_FLAGS, '-nostdlib', '-nostartfiles', '-nodefaultlibs',
                        '-Wl,--no-undefined', '-Wl,-T,' + str(LINKER), SOURCE, '-o', directory / 'guest.elf'], timeout)
        common.checked([tools / 'sh-elf-objcopy', '-O', 'binary', directory / 'guest.elf', directory / 'guest.bin'], timeout)
        image = common.bounded(directory / 'guest.bin', 65536)
    data = json.loads(FIXTURE.read_text())
    data['source_sha256'] = {p: common.sha(ROOT / p, 1024 * 1024) for p in SOURCES}
    data['image'] = {'bytes': len(image), 'sha256': hashlib.sha256(image).hexdigest(), 'load': LOAD, 'entry': LOAD,
                     'bss_start': BSS, 'bss_end': BSS}
    data['oracle'] = build_literals()['oracle']
    data['flags'] = list(FLOAT_FLAGS)
    FIXTURE.write_text(json.dumps(data, indent=2) + '\n')
    print('pinned ' + str(FIXTURE.relative_to(ROOT)) + ' bytes=' + str(len(image)))
    return 0


def admit(root, toolchain, selected=None, timeout=60):
    reviewed = fixture()
    path = Path(selected) if selected else root / 'guest/manifest.json'
    if path.is_symlink() or path.resolve() != root / 'guest/manifest.json':
        raise common.Refusal('invalid_metadata: manifest path')
    data = common.strict(path)
    common.exact_keys(data, ('schema', 'fixture_sha256', 'sources', 'recipes', 'tools', 'flags', 'profile', 'image', 'rights',
                             'runtime_objects', 'symbols', 'artifacts', 'build_seconds'))
    if type(data['schema']) is not int or data['schema'] != 1 or data['fixture_sha256'] != common.sha(FIXTURE):
        raise common.Refusal('invalid_metadata: float manifest schema')
    if type(data['build_seconds']) not in (int, float) or not math.isfinite(data['build_seconds']) or data['build_seconds'] < 0:
        raise common.Refusal('invalid_metadata: build duration')
    expected = expected_symbols(reviewed)
    if (data['image'] != reviewed['image'] or data['sources'] != reviewed['source_sha256'] or data['symbols'] != expected
            or any(type(v) is not int for v in data['symbols'].values())):
        raise common.Refusal('identity_mismatch: guest layout/source')
    if (data['recipes'] != {p: common.sha(ROOT / p) for p in RECIPES} or data['tools'] != common.tool_id(toolchain, timeout)
            or data['flags'] != FLOAT_FLAGS):
        raise common.Refusal('identity_mismatch: float recipe/tool/flags')
    if data['profile'] != 'dreamcast-direct-load-scene' or data['rights'] != common.RIGHTS or data['runtime_objects'] != []:
        raise common.Refusal('invalid_metadata: profile/rights/runtime')
    if (data['artifacts'] != {p: common.sha(root / 'guest' / p, 65536 if p == 'guest.bin' else 16 * 1024 * 1024) for p in common.FILES}
            or common.sha(root / 'guest/guest.bin', 65536) != reviewed['image']['sha256']):
        raise common.Refusal('identity_mismatch: float artifact')
    check_image(common.bounded(root / 'guest/guest.bin', 65536), reviewed)
    return data


# ---- consumer report ---------------------------------------------------------------------------------
OBSERVATIONS = ['completion', 'float_results', 'rounding_modes', 'four_tiles', 'form_results']


def validate_report(result, image_bytes, identity):
    if result.returncode != 0 or result.stderr:
        raise common.Refusal('semantic_mismatch: ' + result.stderr)
    try:
        value = json.loads(result.stdout)
        common.exact_keys(value, ('schema', 'status', 'image_bytes', 'core_identity', 'observations', 'retired'))
        if (type(value['schema']) is not int or value['schema'] != 1 or value['status'] != 'passed'
                or type(value['image_bytes']) is not int or value['image_bytes'] != image_bytes
                or value['core_identity'] != identity or value['observations'] != OBSERVATIONS):
            raise ValueError('identity')
        if type(value['retired']) is not int or value['retired'] != EXPECTED_RETIRED:
            raise ValueError('retired count')
    except (ValueError, KeyError, TypeError) as error:
        raise common.Refusal('missing_output: float protocol') from error
    return value


# Determinism modes: (observation name, exact checks count). The consumer performs 183 split comparisons (the dense start, every
# 37th count, the last two counts and one either side of each of the three status register loads), 3 reset comparisons and 3
# two-instance comparisons; a consumer that dropped any of them is refused.
DETERMINISM = {'split': ('determinism_split', 183), 'reset': ('determinism_reset', 3), 'two-instance': ('determinism_two_instance', 3)}


def validate_determinism(result, mode, image_bytes, identity):
    """Refuses a determinism report whose mode, observation name, identity or checks count is not the expected one."""
    if result.returncode != 0 or result.stderr:
        raise common.Refusal('semantic_mismatch: ' + result.stderr)
    try:
        value = json.loads(result.stdout)
        common.exact_keys(value, ('schema', 'status', 'mode', 'image_bytes', 'core_identity', 'observations', 'checks'))
        name, expected = DETERMINISM[mode]
        if (type(value['schema']) is not int or value['schema'] != 1 or value['status'] != 'passed' or value['mode'] != mode
                or type(value['image_bytes']) is not int or value['image_bytes'] != image_bytes
                or value['core_identity'] != identity or value['observations'] != [name]):
            raise ValueError('identity')
        if type(value['checks']) is not int or value['checks'] != expected:
            raise ValueError('checks')
    except (ValueError, KeyError, TypeError) as error:
        raise common.Refusal('missing_output: float determinism protocol ' + mode) from error
    return value


# ---- positive journey and the six controls ------------------------------------------------------------
FIPR_WORD = 0xF1ED  # FIPR FV4,FV0, stored little-endian as the bytes ED F1
UNSUPPORTED_PREFIX = 'unsupported_instruction'
# Eight failing controls, cheapest first: (mode, exit code, first word of stderr, image kind). The kinds name the image the
# consumer runs: the admitted image, a patched copy, a probe image or a compiled mutant, all written under the controls directory.
CONTROLS = (('wrong-ulp', 77, 'semantic_mismatch', 'admitted'), ('wrong-rounding', 77, 'semantic_mismatch', 'admitted'),
            ('diagnostic-load', 76, 'profile_refused', 'admitted'), ('diagnostic-float', 75, UNSUPPORTED_PREFIX, 'probe'),
            ('unsupported', 75, UNSUPPORTED_PREFIX, 'unsupported'), ('contract-fast', 77, 'semantic_mismatch', 'contract-fast'),
            ('nearest-only', 77, 'semantic_mismatch', 'nearest-only'), ('phase-swapped', 77, 'semantic_mismatch', 'phase-swapped'))
PROBE_IMAGE = bytes([0x00, 0xF0, 0x09, 0x00, 0x09, 0x00, 0x09, 0x00])  # FADD FR0,FR0 then three no-operation words
ZERO_DEFINE, NEAREST_DEFINE = '#define FPSCR_ZERO_VALUE 0x00040001U', '#define FPSCR_NEAREST_VALUE 0x00040000U'


def controls_directory(root):
    directory = root / 'controls'
    if directory.is_symlink():
        raise common.Refusal('invalid_metadata: controls directory link')
    directory.mkdir(exist_ok=True)
    return directory


def write_control(directory, name, content):
    path = common.output_path(directory / name)
    descriptor, temporary = tempfile.mkstemp(prefix='.control-', dir=directory)
    try:
        with os.fdopen(descriptor, 'wb') as stream:
            stream.write(content)
        os.replace(temporary, path)
    finally:
        Path(temporary).unlink(missing_ok=True)
    return path


def unsupported_image(root, data):
    """A copy of the admitted image whose first instruction is the FIPR word; the admitted image is never modified."""
    image = bytearray(common.bounded(root / 'guest/guest.bin', 65536))
    if len(image) < 2 or image[0:2] == FIPR_WORD.to_bytes(2, 'little'):
        raise common.Refusal('invalid_metadata: first instruction word')
    image[0:2] = FIPR_WORD.to_bytes(2, 'little')
    return write_control(controls_directory(root), 'unsupported.bin', bytes(image))


def anchored(text, replacements):
    """Replaces each anchor, which must occur exactly once, so an edit that changed nothing cannot pass as a control."""
    for old, new in replacements:
        if text.count(old) != 1:
            raise common.Refusal('invalid_metadata: mutant anchor ' + old)
        text = text.replace(old, new)
    return text


def compile_mutant(toolchain, directory, name, text, flags, timeout):
    """Compiles a source text with the build link command inside a private temporary directory below the controls directory and
    returns the image bytes; undefined symbols are refused."""
    tools = toolchain / 'prefix/bin'
    with tempfile.TemporaryDirectory(prefix='.mutant-', dir=directory) as temporary:
        work = Path(temporary)
        source = work / (name + '.c')
        source.write_text(text)
        common.checked([tools / 'sh-elf-gcc', *flags, '-nostdlib', '-nostartfiles', '-nodefaultlibs', '-Wl,--no-undefined',
                        '-Wl,-T,' + str(LINKER), source, '-o', work / 'guest.elf'], timeout)
        if common.checked([tools / 'sh-elf-nm', '-u', work / 'guest.elf'], timeout).strip():
            raise common.Refusal('invalid_metadata: mutant ' + name + ' has undefined symbols')
        common.checked([tools / 'sh-elf-objcopy', '-O', 'binary', work / 'guest.elf', work / 'guest.bin'], timeout)
        return common.bounded(work / 'guest.bin', 65536)


def control_images(root, toolchain, reviewed, timeout):
    """Every control image, written under the controls directory only, built once for both lanes. Each compiled or patched
    image must differ from the admitted one; the contraction mutant must hold more multiply-add words."""
    directory = controls_directory(root)
    admitted = common.bounded(root / 'guest/guest.bin', 65536)
    source = SOURCE.read_text()
    flags = [f for f in FLOAT_FLAGS if f != '-ffp-contract=off'] + ['-ffp-contract=fast']
    swapped = anchored(source, ((NEAREST_DEFINE, NEAREST_DEFINE.replace('0x00040000U', '0x00040001U')),
                                (ZERO_DEFINE, ZERO_DEFINE.replace('0x00040001U', '0x00040000U'))))
    built = {'contract-fast': compile_mutant(toolchain, directory, 'contract-fast', source, flags, timeout),
             'nearest-only': compile_mutant(toolchain, directory, 'nearest-only',
                                            anchored(source, ((ZERO_DEFINE, ZERO_DEFINE.replace('0x00040001U', '0x00040000U')),)),
                                            FLOAT_FLAGS, timeout),
             'phase-swapped': compile_mutant(toolchain, directory, 'phase-swapped', swapped, FLOAT_FLAGS, timeout)}
    image = reviewed['image']
    for name, content in built.items():
        if content == admitted or len(content) & 1:
            raise common.Refusal('invalid_metadata: mutant ' + name + ' equals the admitted image or has an odd size')
    contracted = fmac_words(paced.reachable_words(built['contract-fast'], image['load'], (image['entry'],)))
    if contracted <= fmac_words(paced.reachable_words(admitted, image['load'], (image['entry'],))):
        raise common.Refusal('invalid_metadata: contraction mutant holds no more multiply-add words')
    paths = {name: write_control(directory, name + '.bin', content) for name, content in built.items()}
    paths['unsupported'] = unsupported_image(root, None)
    paths['probe'] = write_control(directory, 'diagnostic-float.bin', PROBE_IMAGE)
    paths['admitted'] = root / 'guest/guest.bin'
    return paths


def verify(root, toolchain, controls=False, identity=None, timeout=60):
    data = admit(root, toolchain, timeout=timeout)
    reviewed = fixture()
    if reviewed['oracle']['rounding_phases'] not in (1, 2, 3):
        raise common.Refusal('invalid_metadata: rounding phase count')
    admitted = common.sha(root / 'guest/guest.bin', 65536)
    images = control_images(root, toolchain, reviewed, timeout) if controls else None
    cases = []
    refused = 0
    for lane in ('installed', 'relocated'):
        record = common.strict(root / ('consumer-' + lane + '.json'))
        common.exact_keys(record, ('executable', 'core_identity', 'executable_sha256', 'core_sources'))
        if record['core_sources'] != {p: common.sha(ROOT / p) for p in paced.CORE_SOURCES} or (identity and record['core_identity'] != identity):
            raise common.Refusal('identity_mismatch: current Core')
        executable = Path(record['executable'])
        if not executable.resolve().is_relative_to(toolchain / 'consumers') or common.sha(executable, 256 * 1024 * 1024) != record['executable_sha256']:
            raise common.Refusal('identity_mismatch: retained float consumer')
        args = [executable, root / 'guest/guest.bin', str(data['image']['bytes'])]
        result = common.execute(args, timeout)
        value = validate_report(result, data['image']['bytes'], record['core_identity'])
        cases.append({'name': lane, 'status': 'passed', 'report': value, 'core_identity': record['core_identity'],
                      'stdout': result.stdout, 'stderr': result.stderr, 'exit_code': result.returncode})
        if controls:
            for mode in DETERMINISM:
                result = common.execute([*args, mode], timeout)
                value = validate_determinism(result, mode, data['image']['bytes'], record['core_identity'])
                cases.append({'name': lane + '-' + mode, 'status': 'passed', 'report': value, 'exit_code': result.returncode})
            for mode, expected, reason, kind in CONTROLS:
                path = images[kind]
                size = str(path.stat().st_size)
                if kind in ('admitted', 'probe'):
                    chosen = [executable, path, size, mode]
                else:
                    chosen = [executable, path, size]  # a mutant runs the positive journey and must fail it
                result = common.execute(chosen, timeout)
                if result.returncode != expected or not result.stderr.startswith(reason):
                    raise common.Refusal('harness_error: float negative reason ' + lane + '-' + mode)
                cases.append({'name': lane + '-' + mode, 'status': 'expected_failure', 'exit_code': result.returncode,
                              'stderr': result.stderr})
                print('CONTROL float ' + lane + '-' + mode + ' reason=' + reason + ' exit=' + str(result.returncode))
                refused += 1
    if common.sha(root / 'guest/guest.bin', 65536) != admitted or admitted != reviewed['image']['sha256']:
        raise common.Refusal('identity_mismatch: admitted image changed during verification')
    report = {'schema': 1, 'status': 'passed', 'manifest_sha256': common.sha(root / 'guest/manifest.json'),
              'image_sha256': data['image']['sha256'], 'rounding_phases': reviewed['oracle']['rounding_phases'], 'cases': cases}
    common.write(root / ('float-controls.json' if controls else 'float-positive.json'), report)
    if controls:
        print('PASS: float_guest_contract installed relocated controls=' + str(refused) + '/' + str(2 * len(CONTROLS)))
    else:
        print('PASS: float installed/relocated journey')


# ---- read-only tool identity trial -------------------------------------------------------------------
def trial_tools(root, toolchain, timeout=60):
    """tool_id takes no flags: the evidence that the separate flags leave the attested identity alone is a compile between
    two identity reads, with the attestation file hash equal before and after. No bootstrap is run."""
    attestation = toolchain / 'toolchain-attestation.json'
    lock = ROOT / 'tools/sh4-toolchain.json'
    before_id, before_hash, before_lock = common.tool_id(toolchain, timeout), common.sha(attestation), common.sha(lock)
    trial = root / 'trial'
    if trial.is_symlink():
        raise common.Refusal('invalid_metadata: trial directory link')
    trial.mkdir(exist_ok=True)
    probe = trial / 'probe.c'
    probe.write_text('float probe(const volatile float *p) { return p[0] + p[1]; }\n')
    common.checked([toolchain / 'prefix/bin/sh-elf-gcc', *FLOAT_FLAGS, '-c', probe, '-o', trial / 'probe.o'], timeout)
    after_id, after_hash, after_lock = common.tool_id(toolchain, timeout), common.sha(attestation), common.sha(lock)
    if before_id != after_id or before_hash != after_hash or before_lock != after_lock:
        raise common.Refusal('identity_mismatch: tool identity moved around a float-flag compile')
    print('lock_sha256=' + before_lock)
    print('attestation_sha256=' + before_hash)
    print('PASS: tool identity and attestation unchanged around a float-flag compile')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('action', choices=('literals', 'search', 'pin', 'trial-tools', 'build', 'admit', 'verify-positive', 'verify-controls'))
    p.add_argument('--check', action='store_true')
    p.add_argument('--scratch', default=SCRATCH)
    p.add_argument('--toolchain', default='build-phase9')
    p.add_argument('--timeout', type=int, default=60)
    p.add_argument('--identity-file', type=Path)
    a = p.parse_args()
    if not 1 <= a.timeout <= 60:
        p.error('timeout must be 1..60')
    try:
        if a.action == 'literals':
            return literals(a.check)
        if a.action == 'search':
            return search()
        if a.action == 'pin':
            return pin(common.workspace(a.toolchain), a.timeout)
        root = workspace(a.scratch)
        tools = common.workspace(a.toolchain)
        if a.action == 'trial-tools':
            trial_tools(root, tools, a.timeout)
        elif a.action == 'build':
            build(root, tools, a.timeout)
        elif a.action == 'admit':
            admit(root, tools, timeout=a.timeout)
            print('PASS: float admission')
        else:
            identity = common.bounded(a.identity_file, 256).decode().strip() if a.identity_file else None
            verify(root, tools, a.action == 'verify-controls', identity, a.timeout)
    except (common.Refusal, OSError, ValueError, KeyError, TypeError) as error:
        print(str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
