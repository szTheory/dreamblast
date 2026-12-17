"""Pins for the thirteen single-precision forms added after the first float slice: decode rows by batch, instruction words,
own literals and the seeded sweep (stdlib only, run as python3 -I with asserts on).

Group rows: the eight pinned decode rows are well formed, mutually disjoint, disjoint from every existing row and from the
six refused forms, FRCHG and FSCHG; word counts and the per-batch and cumulative totals are computed from the masks and
compared with the pinned numbers. With a stage (a, b or c) the Core row table must equal the existing 174 rows plus the
pinned rows of the batches up to that stage; auto picks the stage whose cumulative row count equals the Core's.
Group words: every pinned instruction word is rebuilt from its row and form, rendered back to its assembly text and matched
by exactly one pinned row; the swapped-field controls differ from the intended words. From stage a on, the C literals suite
must hold every word of the landed batches when that file exists.
Group literals: schema, group minima, unique ids, manual section numbers only in the cite fields, every word equal to the
assembly of its form, every expected value equal to the independent model, and the FPU-disable entry cases consistent with
the exception entry table. The group `flush-grid` states the grid reading of the flush rule as the expected value and
carries all three readings, each checked against the model. An entry is PENDING while it carries the marker: it is reported
separately and never counted as passed until the batch that decodes its form lands; once the Core row table reaches the
batch of an entry the marker must be gone, so the entry is counted and must be in the literals suite.
Group sweep: tools/float_sweep.py regenerates the committed include byte for byte, and the include is at most 256 KiB.
Group anchors: every anchor of the float mutation lane table (loaded by path, never run) belongs to a group of the literals
suite, has a unique id, appears exactly once in the Core text, is not inside a comment and equals its pinned SHA-256; four
controls (anchor edited, duplicated, missing, inside a comment) are rejected for their own reasons.
Group source: every Core source, the internal header and the public header hold none of the host floating-point tokens of the
earlier float pin test (the list is loaded from that file by path, comments included; four controls inject a token in code, in a
comment, as a library header include and as a rounding-environment word); and the Core holds no mutable state: after comments,
literals and preprocessor lines are removed, every file-scope object definition and every `static` object definition at any depth
must be const-qualified (constant tables, static functions, prototypes and struct members stay allowed), with three controls that
must fail, four that must pass and a baseline run that proves the current Core is clean.
The pins and literals are written before any Core row exists; a changed pin needs a recorded reason."""
import argparse
import contextlib
import copy
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import re
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
PINS = ROOT / 'tests/fixtures/sh4/float_breadth_pins.json'
LITERALS = ROOT / 'tests/fixtures/sh4/float_breadth_literals.json'
PHASE_PINS = ROOT / 'tests/fixtures/sh4/float_pins.json'
SWEEP = ROOT / 'tests/fixtures/sh4/float_sweep.inc'
C_SUITE = ROOT / 'tests/test_float_literals.c'
LANE = ROOT / 'tests/test_float_mutation_lane.py'
CORE_FILES = ('db_cpu.c', 'db_fpu.c', 'dreamblast.c', 'db_internal.h')
STAGES = ('a', 'b', 'c')
# SHA-256 of the anchor text of every mutant of the float mutation lane; a changed anchor needs a recorded reason.
ANCHOR_DIGESTS = {
    'rn-for-rz': '13667069d6fa51cd5aaa7239815f69cd25dec3ebc9457ece8d2b435489119a17',
    'dn-ignored': '26133cd7c363e51cce785d7fb2f263811198380b28ec1ea00cb642d3900937e4',
    'fd-ignored': 'ce7331403d34c210949e8992b438ca9da554d1178b3d0a7988297f6cf97a3aec',
    'host-nan-pattern': 'e2b0b3f40a750e3ffee0e4792e208de91d700f1a6e58b1bacbb0fecf3cecd046',
    'fd-slot-expevt': '1f311201ef6d33aa3961257386e2de59b20953db7f2416607898bd5f97d5c508',
    'float-rm-ignored': 'a3f9b77a2c6c342a7e354e3d6d0e2137c85d8a828f02db16003eba1f015fcc1f',
    'ftrc-denormal-unflushed': '3fed1b5e77332c40523a7cf23594d8d801c2edb82cfc67517a1ef0b117e7b060',
    'ftrc-nan-default': '17e69e570bbb9be338d706caa0a5ca5355f6e0f111cce600d7725244d55afc5b',
    'ftrc-sat-off-by-one': '0ad52be07a7ac087324fea4f45271857711fa2a69cec50bd6eeaa7452432e13d',
    'fcmp-gt-as-ge': '0091f45227b095d0b319021bc989f0891e69beb4f801f50a8342c892ea81faa3',
    'fneg-noop': 'ec6c1b37adacbf081350857bf0d988de0969ba2b32aad11a8f3f005b97f918bf',
    'form-sets-flag': '174f1358d78cdb35bc6f2fd6c7cbb2f62ed5118acbe46f3af107601929d28b06',
    'fmac-two-roundings': '30a1218d79203b3a9e39268afe87c205f86107cdd4cae986177f3e335289ca00',
    'fmac-addend-dropped': 'd72d7dcf7036bcc9a1095708be42ef006750e3f95b8919828d169081f741ba4d',
    'fsqrt-rm-ignored': '461cb454e86753fea990b19397dbcc0ebabe7b2a036f29571010cb8a361abf7e',
    'fsqrt-negzero-as-positive': 'fae430590c43bf20be39eafb1226b5bbaadda9d6a132eb4219d369f364137fee',
    'fdiv-zero-divisor-sign': '797af0b5ebaf2573fc77b8f74cdbcb81c4504b2c48fbd607e74b3dde22fa44c6',
    'fdiv-rm-ignored': 'c6b69e97b0802168e8bde6f5da58f2444c2bc09fae0f5d08d14b20074585946b',
    'flush-before-rounding': '9a83878b024149205b9fab88b3c7476fbd02b2e4eeec58661f2ced7b6defa40b',
    'flush-after-rounding': '55c6b9709cba9153172bd64394c75d98cdd7d0ee2381e1db08d6c9d3a412dcca',
    'fd-entry-consumes-budget': 'b08a4438274b38baa1b7fc79a6c931959c98e09165c7f71e96bf5b579960e1c2',
    # closes a review gap of the earlier float phase: the saved address in a delay slot; group fd-exception, case fd-slot-fadd-after-taken-branch
    'fd-slot-spc': 'a51f20c4969f443b122a98506fb12787b280f572eea151c9fe07038f24fae41e',
    # closes a review gap of the earlier float phase: a delay-slot fault must drop the pending branch; group fd-exception, case fd-slot-fadd-after-taken-branch
    'fd-slot-pending-kept': '94c4a9cdb04b3b78e8cdc03adb62ffb8f11e6c01d5c72e897586b160e4e74d5a',
    # closes a review gap of the earlier float phase: SR.BL set stops inside the FD gate; group fd-exception, case fd-block-bit-set-stays-unsupported
    'fd-bl-no-stop': '62e6f8f04f1d6a7cc0c8c042a05d148f46e9adb97fca7f88c9f019864df950a9',
    # closes a review gap of the earlier float phase: the status register forms of FPUL and FPSCR take the exception; group fd-exception, case fd-lds-fpscr
    'fd-row-clause-f-only': '0d0471576857939f46b8736dee6020982574de03b2392eb46281bf6a53756e8f',
    # closes a review gap of the earlier float phase: the word FFFD stays outside the F-prefix rule; group fd-exception, case fd-fffd-is-not-an-fpu-instruction
    'fd-fffd-faults': '3faa5d67d26baf75d211520309c7b69d7017bf52a2b1806fc14ac859a03cfa3b',
    # closes a review gap of the earlier float phase: FCMP/EQ is equality, not ordering; group compare, case compare-eq-different
    'fcmp-eq-as-ordering': 'd14545f4e7cf057c776339df11a34f6a8b98ff9df327e49c2d998f8487f7a61c',
    # closes a review gap of the earlier float phase: a divide overflow under round toward zero gives the largest finite value; group div, case div-overflow-rz
    'fdiv-overflow-rz-infinite': 'f9ad4a762cb2b1ed92b5c24b7ac1456704a12743eeca78df5607248e0c286a62',
    # closes a review gap of the earlier float phase: the sticky unit of a fused multiply-add subtraction; group fmac, case fmac-model-gap-product-above-by-62-rz
    'fmac-sticky-unit': '324472218fd7800182c037b163107a9be823f2f4fef2544e39479fdebfbb0a45',
}
CUMULATIVE_ROWS = {'none': 174, 'a': 179, 'b': 181, 'c': 182}
PINNED_PROFILES = ['DB_ROW_PROGRAM', 'DB_ROW_SCENE']
HEX = re.compile(r'0x[0-9A-F]{4}\Z')
HEX32 = re.compile(r'0x[0-9A-F]{8}\Z')
CITE = re.compile(r'[0-9]+(\.[0-9]+)*(, [0-9]+(\.[0-9]+)*)*\Z')
ROW_KEYS = {'batch', 'label', 'mask', 'match', 'variant_mask', 'profiles', 'op', 'words', 'forms'}
FORM_KEYS = {'name', 'extra', 'asm', 'n_role', 'm_role'}
WORD_KEYS = {'asm', 'row', 'form', 'word', 'n', 'm', 'n_reg', 'm_reg'}
LIT_KEYS = {'id', 'group', 'batch', 'form', 'asm', 'word', 'fpscr', 'inputs', 'expected', 'cite', 'derivation'}
PENDING_GROUP = 'flush-grid'
GROUP_MINIMA = {'rounding': 14, 'denormal': 14, 'nan': 20, 'convert': 16, 'compare': 16, 'bits': 12, 'fpscr': 25,
                'div': 12, 'sqrt': 12, 'fmac': 10}
TOTAL_MINIMUM = 130
FD_MINIMUM = 10
FD_REQUIRED = {
    'fd-plain-fadd', 'fd-slot-fadd-after-taken-branch', 'fd-slot-fadd-after-branch-not-taken', 'fd-unrowed-fipr-word',
    'fd-fffd-is-not-an-fpu-instruction', 'fd-lds-fpscr', 'fd-sts-fpul', 'fd-lds-l-fpul', 'fd-sts-l-fpscr',
    'fd-priority-over-pr-set', 'fd-priority-over-unsupported-fpscr', 'fd-non-fpu-lds-mach-executes',
    'fd-non-fpu-sts-pr-executes', 'fd-block-bit-set-stays-unsupported', 'fd-diagnostic-profile-still-refuses',
    'fd-retired-count-plain'}
SR_FD, SR_BL, SR_ENTRY_BITS = 0x8000, 0x10000000, 0x70000000
FPUL_FPSCR_FAMILIES = {0x406A, 0x4066, 0x405A, 0x4056, 0x005A, 0x4052, 0x006A, 0x4062}
FILE_CAP = 4 * 1024 * 1024
FRCHG_FSCHG = (0xFBFD, 0xF3FD)


def load_module(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


vec = load_module('vectors', 'tools/vectors.py')
fm = load_module('float_model', 'tools/float_model.py')
sweep = load_module('float_sweep', 'tools/float_sweep.py')


def read_text(path):
    with open(path, 'rb') as stream:
        data = stream.read(FILE_CAP + 1)
    assert len(data) <= FILE_CAP, 'input over its byte bound: ' + str(path)
    return data.decode('utf-8')


def strict_json(text):
    def pairs(items):
        result = {}
        for key, value in items:
            assert key not in result, 'duplicate JSON key: ' + key
            result[key] = value
        return result

    def constant(_):
        raise AssertionError('non-finite JSON number')
    return json.loads(text, object_pairs_hook=pairs, parse_constant=constant)


def fail(reason, detail):
    raise AssertionError('%s: %s' % (reason, detail))


def hexval(text):
    assert isinstance(text, str) and HEX.match(text), 'malformed hex value: %r' % (text,)
    return int(text, 16)


def hex32(text):
    assert isinstance(text, str) and HEX32.match(text), 'malformed 32-bit hex value: %r' % (text,)
    return int(text, 16)


# ---- rows --------------------------------------------------------------------------------------
def pinned_rows(pins, through=None):
    """Pinned rows as decode-row dictionaries, batches up to and including `through` (all when None, none for 'none')."""
    if through is None:
        allowed = STAGES
    elif through == 'none':
        allowed = ()
    else:
        allowed = STAGES[:STAGES.index(through) + 1]
    return [{'mask': hexval(item['mask']), 'match': hexval(item['match']), 'profiles': set(item['profiles']),
             'op': item['op'], 'label': item['label'], 'batch': item['batch']}
            for item in pins['rows'] if item['batch'] in allowed]


def row_key(row):
    return (row['mask'], row['match'], tuple(sorted(row['profiles'])), row['op'])


def rows_digest(rows):
    text = '\n'.join('%04x %04x %s %s' % (key[0], key[1], '|'.join(key[2]), key[3]) for key in sorted(row_key(r) for r in rows))
    return hashlib.sha256(text.encode('ascii')).hexdigest()


def word_count(row):
    return 1 << bin(~row['mask'] & 0xFFFF).count('1')


def coverage_counts(rows):
    words, _ = vec.row_profile_coverage(rows, 'float')
    return {profile: len(items) for profile, items in words.items()}


def refused_word(word):
    return word >> 12 == 0xF and (word in FRCHG_FSCHG or any(word & mask == value for _, mask, value in vec.REFUSED_FORMS))


def check_row_forms(item):
    """Forms of one row: register fields and variant bits partition the free bits, every variant is one form."""
    label = item['label']
    mask, match, variant = hexval(item['mask']), hexval(item['match']), hexval(item['variant_mask'])
    free = ~mask & 0xFFFF
    forms = item['forms']
    n_free = [form['n_role'] != 'fixed' for form in forms]
    m_free = [form['m_role'] != 'fixed' for form in forms]
    if len(set(n_free)) != 1 or len(set(m_free)) != 1:
        fail('row_role', label + ' forms disagree about the register fields')
    registers = (0x0F00 if n_free[0] else 0) | (0x00F0 if m_free[0] else 0)
    if registers & ~free or variant & ~free or registers & variant or (registers | variant) != free:
        fail('row_role', '%s: register fields and variant bits do not partition the free bits of the mask' % label)
    if len(forms) != 1 << bin(variant).count('1'):
        fail('row_role', '%s: %d forms for %d variant bits' % (label, len(forms), bin(variant).count('1')))
    extras = set()
    for form in forms:
        if set(form) != FORM_KEYS:
            fail('row_keys', label + ' form keys')
        extra = hexval(form['extra'])
        if extra & ~variant:
            fail('row_match', '%s %s extra leaves the variant bits' % (label, form['name']))
        extras.add(extra)
        for field, role in (('n', form['n_role']), ('m', form['m_role'])):
            placeholder = '{%s}' % field
            if role == 'fixed':
                if placeholder in form['asm']:
                    fail('row_role', '%s fixed field %s appears in the text' % (form['name'], field))
            elif 'FR' + placeholder not in form['asm']:
                fail('row_role', '%s %s role does not match the text' % (form['name'], field))
    if len(extras) != len(forms):
        fail('duplicate_row', label + ' has two forms on the same variant bits')


def check_rows(pins, existing):
    items = pins['rows']
    assert pins['schema'] == 1
    if len(items) != 8:
        fail('row_count', '%d pinned rows, expected 8' % len(items))
    labels = [item['label'] for item in items]
    for item in items:
        if set(item) != ROW_KEYS:
            fail('row_keys', item.get('label'))
        if item['profiles'] != PINNED_PROFILES or item['op'] != 'DB_OP_FPU' or item['batch'] not in STAGES:
            fail('row_profile', item['label'])
        mask, match = hexval(item['mask']), hexval(item['match'])
        if match & ~mask & 0xFFFF:
            fail('row_match', item['label'])
        check_row_forms(item)
    if len(set(labels)) != len(labels):
        fail('duplicate_row', 'a label occurs twice')
    rows = pinned_rows(pins)
    if len({row_key(row) for row in rows}) != len(rows):
        fail('duplicate_row', 'a mask and match occurs twice')
    per_batch = {batch: [row for row in rows if row['batch'] == batch] for batch in STAGES}
    if [len(per_batch[batch]) for batch in STAGES] != [5, 2, 1]:
        fail('batch_rows', 'batches hold %s rows, expected 5, 2 and 1' % [len(per_batch[b]) for b in STAGES])
    try:
        vec.row_profile_coverage(rows, 'float')
    except vec.VectorRefusal as error:
        fail('overlap_pinned', str(error))
    try:
        vec.row_profile_coverage(list(existing) + rows, 'float')
    except vec.VectorRefusal as error:
        fail('overlap_existing', str(error))
    for row in rows:
        for word in vec.decode_row_words(row):
            if refused_word(word):
                fail('refused_form', '%s decodes the refused or unrelated word 0x%04X' % (row['label'], word))
    for item, row in zip(items, rows):
        if word_count(row) != item['words'] or len(list(vec.decode_row_words(row))) != item['words']:
            fail('wrong_count', '%s pins %d words, mask gives %d' % (item['label'], item['words'], word_count(row)))
    base = pins['baseline']
    base_counts = coverage_counts(existing)
    if (len(existing), base_counts['scene'], base_counts['program'], base_counts['diagnostic']) != (
            base['rows'], base['scene_words'], base['program_words'], base['diagnostic_words']):
        fail('baseline', 'existing rows %d and counts %s differ from the pinned baseline' % (len(existing), base_counts))
    if rows_digest(existing) != base['rows_sha256']:
        fail('baseline', 'existing rows differ from the pinned digest')
    cumulative, total_added = [], 0
    for batch in STAGES:
        cumulative.extend(per_batch[batch])
        pin = pins['batches'][batch]
        added = sum(word_count(row) for row in per_batch[batch])
        counts = coverage_counts(list(existing) + cumulative)
        computed = (len(per_batch[batch]), added, len(existing) + len(cumulative), counts['scene'], counts['program'],
                    counts['diagnostic'])
        pinned = (pin['rows'], pin['words'], pin['cumulative_rows'], pin['cumulative_scene_words'],
                  pin['cumulative_program_words'], pin['cumulative_diagnostic_words'])
        if computed != pinned:
            fail('wrong_total', 'batch %s computes %s, pins %s' % (batch, computed, pinned))
        total_added += added
        if (counts['scene'] - base_counts['scene'], counts['program'] - base_counts['program']) != (total_added, total_added):
            fail('wrong_total', 'batch %s deltas do not add up' % batch)
        if pin['cumulative_rows'] != CUMULATIVE_ROWS[batch]:
            fail('wrong_total', 'batch %s cumulative rows' % batch)


def split_core(core_rows, pins):
    pinned = {row_key(row) for row in pinned_rows(pins)}
    return [row for row in core_rows if row_key(row) not in pinned]


def resolve_stage(stage, core_rows):
    if stage != 'auto':
        return stage
    for name, count in CUMULATIVE_ROWS.items():
        if count == len(core_rows):
            return name
    fail('stage', 'the Core holds %d rows, expected one of %s' % (len(core_rows), sorted(CUMULATIVE_ROWS.values())))


def check_stage(core_rows, pins, stage):
    existing = split_core(core_rows, pins)
    expected = existing + pinned_rows(pins, stage)
    if len(existing) != pins['baseline']['rows'] or rows_digest(existing) != pins['baseline']['rows_sha256']:
        fail('stage', 'the Core rows other than the pinned rows differ from the existing rows')
    if sorted(row_key(row) for row in core_rows) != sorted(row_key(row) for row in expected):
        fail('stage', 'the Core row table is not the existing rows plus the pinned rows through stage ' + stage)
    if len(core_rows) != CUMULATIVE_ROWS[stage]:
        fail('stage', 'row count %d for stage %s' % (len(core_rows), stage))


# ---- form table --------------------------------------------------------------------------------
def form_table(pins):
    """Every form with its match word, variant bits, text template and register roles: the breadth rows plus the three
    first-slice arithmetic rows read from the other pin file (never edited here)."""
    table = {}
    for item in pins['rows']:
        for form in item['forms']:
            assert form['name'] not in table, 'duplicate form ' + form['name']
            table[form['name']] = {'match': hexval(item['match']) | hexval(form['extra']), 'mask': hexval(item['mask']),
                                   'variant': hexval(item['variant_mask']), 'asm': form['asm'], 'n_role': form['n_role'],
                                   'm_role': form['m_role'], 'batch': item['batch'], 'row': item['label']}
    phase = strict_json(read_text(PHASE_PINS))
    for item in phase['rows']:
        name = item['asm'].split(' ')[0]
        if item['label'] in ('fadd', 'fsub', 'fmul'):
            table[name] = {'match': hexval(item['match']), 'mask': hexval(item['mask']), 'variant': 0, 'asm': item['asm'],
                           'n_role': 'fpr_dest_and_left', 'm_role': 'fpr_right', 'batch': 'a', 'row': item['label']}
    assert {'FADD', 'FSUB', 'FMUL'} <= set(table), 'the first-slice rows are missing'
    return table


def fields_of(form, word):
    """Register numbers a word carries for a form: n from bits 11..8 and m from bits 7..4 unless the role is fixed."""
    n = (word >> 8) & 15 if form['n_role'] != 'fixed' else None
    m = (word >> 4) & 15 if form['m_role'] != 'fixed' else None
    return n, m


def assemble(form, n, m):
    return form['match'] | ((n or 0) << 8) | ((m or 0) << 4)


def render_asm(form, n, m):
    return form['asm'].format(n=n, m=m)


# ---- words -------------------------------------------------------------------------------------
def check_words(pins, stage, suite_text):
    forms = form_table(pins)
    rows = {item['label']: item for item in pins['rows']}
    pinned = pinned_rows(pins)
    seen = {}
    for entry in pins['words']:
        if set(entry) - {'swapped_control_for'} != WORD_KEYS:
            fail('word_keys', entry.get('asm'))
        form = forms[entry['form']]
        if entry['row'] not in rows or form['row'] != entry['row']:
            fail('word_owner', '%s names row %s, its form belongs to %s' % (entry['asm'], entry['row'], form['row']))
        word, n, m = hexval(entry['word']), entry['n'], entry['m']
        expect_n, expect_m = form['n_role'] != 'fixed', form['m_role'] != 'fixed'
        for value, expected in ((n, expect_n), (m, expect_m)):
            if (value is None) == expected or (value is not None and not (type(value) is int and 0 <= value < 16)):
                fail('word_fields', '%s field shape' % entry['asm'])
        rebuilt = assemble(form, n, m)
        if rebuilt != word:
            swapped = assemble(form, m, n) if (n is not None and m is not None) else None
            fail('swapped_fields' if swapped == word else 'word_fields',
                 '%s: n=%s m=%s rebuild to 0x%04X, pinned 0x%04X' % (entry['asm'], n, m, rebuilt, word))
        if fields_of(form, word) != (n, m) or (word & form['mask'] & ~form['variant']) != (form['match'] & form['mask'] & ~form['variant']):
            fail('word_fields', entry['asm'] + ' fixed bits')
        owners = [item['label'] for item, row_ in zip(pins['rows'], pinned) if word & row_['mask'] == row_['match']]
        if owners != [entry['row']]:
            fail('word_owner', '%s is matched by %s' % (entry['asm'], owners))
        if refused_word(word):
            fail('refused_form', '%s is a refused-form word' % entry['asm'])
        n_reg, m_reg = (None if n is None else 'FR%d' % n), (None if m is None else 'FR%d' % m)
        if (entry['n_reg'], entry['m_reg']) != (n_reg, m_reg):
            fail('word_fields', '%s registers %s/%s, roles give %s/%s' % (entry['asm'], entry['n_reg'], entry['m_reg'], n_reg, m_reg))
        if render_asm(form, n, m) != entry['asm']:
            fail('word_text', '%s renders as %s' % (entry['asm'], render_asm(form, n, m)))
        seen[word] = entry
    if len(seen) != len(pins['words']):
        fail('word_keys', 'a pinned word occurs twice')
    controls = [entry for entry in pins['words'] if 'swapped_control_for' in entry]
    if len(controls) != 3:
        fail('word_control', 'exactly three swapped-field controls are pinned')
    for control in controls:
        intended = seen.get(hexval(control['swapped_control_for']))
        if intended is None or hexval(control['word']) == hexval(intended['word']) or control['form'] != intended['form'] or (
                control['n'], control['m']) != (intended['m'], intended['n']):
            fail('word_control', '%s must be the intended word with its two register fields swapped' % control['asm'])
    if stage in STAGES and suite_text:
        landed = STAGES[:STAGES.index(stage) + 1]
        for entry in pins['words']:
            if rows[entry['row']]['batch'] in landed and re.search(
                    r'0[xX]%04X\b' % hexval(entry['word']), suite_text, re.IGNORECASE) is None:
                fail('word_in_suite', '%s (%s) is not a hexadecimal literal of the literals suite' % (entry['word'], entry['asm']))


# ---- literals ----------------------------------------------------------------------------------
def model_state(entry, form, flush):
    """Post-state of one literal from the independent model: only registers named in the inputs, plus FPUL and T."""
    word, fpscr = hexval(entry['word']), hex32(entry['fpscr'])
    mode = fpscr & 3
    n, m = fields_of(form, word)
    fr = {int(key): hex32(value) for key, value in entry['inputs']['fr'].items()}
    fpul = hex32(entry['inputs']['fpul']) if 'fpul' in entry['inputs'] else None
    result = {'fr': dict(fr), 'fpscr': fpscr}
    name = entry['form']
    if name == 'FADD':
        result['fr'][n] = fm.add(fr[n], fr[m], mode, flush)
    elif name == 'FSUB':
        result['fr'][n] = fm.sub(fr[n], fr[m], mode, flush)
    elif name == 'FMUL':
        result['fr'][n] = fm.mul(fr[n], fr[m], mode, flush)
    elif name == 'FDIV':
        result['fr'][n] = fm.div(fr[n], fr[m], mode, flush)
    elif name == 'FCMP/EQ':
        result['t'] = fm.fcmp_eq(fr[n], fr[m])
    elif name == 'FCMP/GT':
        result['t'] = fm.fcmp_gt(fr[n], fr[m])
    elif name == 'FMAC':
        result['fr'][n] = fm.fmac(fr[0], fr[m], fr[n], mode, flush)
    elif name == 'FSTS':
        result['fr'][n] = fpul
    elif name == 'FLDS':
        result['fpul'] = fr[n]
    elif name == 'FLOAT':
        result['fr'][n] = fm.from_int(fpul, mode)
    elif name == 'FTRC':
        result['fpul'] = fm.ftrc(fr[n])
    elif name == 'FNEG':
        result['fr'][n] = fm.fneg(fr[n])
    elif name == 'FABS':
        result['fr'][n] = fm.fabs(fr[n])
    elif name == 'FSQRT':
        result['fr'][n] = fm.sqrt(fr[n], mode, flush)
    elif name == 'FLDI0':
        result['fr'][n] = fm.FLDI0
    elif name == 'FLDI1':
        result['fr'][n] = fm.FLDI1
    else:
        fail('literal_form', 'unknown form ' + name)
    if fpul is not None and 'fpul' not in result:
        result['fpul'] = fpul
    return result


def compare_expected(entry, predicted):
    expected = entry['expected']
    got_fr = {int(key): hex32(value) for key, value in expected['fr'].items()}
    if got_fr != predicted['fr']:
        fail('literal_model_mismatch', '%s: registers %s, model %s' % (
            entry['id'], {k: '0x%08X' % v for k, v in got_fr.items()}, {k: '0x%08X' % v for k, v in predicted['fr'].items()}))
    for key in ('fpul', 't'):
        if (key in expected) != (key in predicted):
            fail('literal_model_mismatch', '%s: %s presence' % (entry['id'], key))
        if key in predicted and (hex32(expected[key]) if key == 'fpul' else expected[key]) != predicted[key]:
            fail('literal_model_mismatch', '%s: %s differs from the model' % (entry['id'], key))
    if hex32(expected['fpscr']) != predicted['fpscr']:
        fail('literal_model_mismatch', '%s: FPSCR must be unchanged' % entry['id'])


def check_literal(entry, forms):
    if set(entry) - {'pending', 'variants'} != LIT_KEYS:
        fail('literal_keys', entry.get('id'))
    ident = entry['id']
    if not isinstance(entry['derivation'], str) or not entry['derivation'].strip():
        fail('empty_derivation', ident)
    if not isinstance(entry['cite'], str) or not entry['cite'].strip():
        fail('empty_cite', ident)
    if not CITE.match(entry['cite']):
        fail('cite_pattern', '%s cites %r, only manual section numbers are allowed' % (ident, entry['cite']))
    if entry['form'] not in forms:
        fail('literal_form', ident)
    form = forms[entry['form']]
    word = hexval(entry['word'])
    n, m = fields_of(form, word)
    if assemble(form, n, m) != word or render_asm(form, n, m) != entry['asm'] or entry['batch'] != form['batch'].upper():
        fail('literal_word', '%s: word 0x%04X does not assemble from form %s' % (ident, word, entry['form']))
    pending = 'pending' in entry
    flush = entry['group'] == PENDING_GROUP
    if flush != ('variants' in entry) or (pending and not flush):
        fail('pending_unmarked', ident)
    if pending and entry['pending'] != PENDING_GROUP:
        fail('pending_unmarked', ident)
    fpscr = hex32(entry['fpscr'])
    if fm.fpscr_refused(fm.fpscr_write(fpscr)):
        fail('literal_fpscr', '%s: FPSCR 0x%08X is outside the supported set' % (ident, fpscr))
    if not flush:
        compare_expected(entry, model_state(entry, form, 'grid'))
        return
    if set(entry['variants']) != set(fm.FLUSH_VARIANTS):
        fail('variant_mismatch', ident + ' variants')
    dest = fields_of(form, word)[0]
    for variant in fm.FLUSH_VARIANTS:
        predicted = model_state(entry, form, variant)
        if hex32(entry['variants'][variant]) != predicted['fr'][dest]:
            fail('variant_mismatch', '%s: reading %s' % (ident, variant))
    if hex32(entry['expected']['fr'][str(dest)]) != hex32(entry['variants']['grid']):
        fail('variant_mismatch', '%s: the expected value must be the grid reading' % ident)
    compare_expected(entry, model_state(entry, form, 'grid'))
    if len({hex32(value) for value in entry['variants'].values()}) < 2:
        fail('variant_mismatch', '%s: the readings do not differ' % ident)


def fault_word(case):
    for item in case['program']:
        if item['addr'] == case['fault_addr']:
            return hexval(item['word'])
    fail('fd_case', case['id'] + ' fault address is not in the program')


def check_fd_case(case):
    """Entry facts of one case against the exception entry table and an independent predicate."""
    ident = case['id']
    addresses = [hex32(item['addr']) for item in case['program']]
    entry = hex32(case['entry'])
    if addresses != [entry + 2 * index for index in range(len(addresses))]:
        fail('fd_case', ident + ' program addresses')
    word = fault_word(case)
    sr, fault_addr, vbr = hex32(case['sr_before']), hex32(case['fault_addr']), hex32(case['vbr'])
    if not sr & SR_FD or not case['sr_before'].startswith('0x'):
        fail('fd_case', ident + ' needs FD set')
    index = (fault_addr - entry) // 2
    previous = hexval(case['program'][index - 1]['word']) if index else 0
    delayed_branch = (previous & 0xF000) == 0xA000 or (previous & 0xFF00) in (0x8D00, 0x8F00)
    if case['in_delay_slot'] != delayed_branch:
        fail('fd_case', ident + ' delay slot flag against the preceding word')
    fpu_word = ((word >> 12) == 0xF and word != 0xFFFD) or (word & 0xF0FF) in FPUL_FPSCR_FAMILIES
    expected = case['expected']
    if case['profile'] == 'diagnostic' or sr & SR_BL or word == 0xFFFD:
        outcome = 'unsupported-stop'
    elif fpu_word:
        outcome = 'fpu-disable-exception'
    else:
        outcome = 'executes-normally'
    if expected['outcome'] != outcome:
        fail('fd_case', '%s outcome %s, entry rules give %s' % (ident, expected['outcome'], outcome))
    if outcome != 'fpu-disable-exception':
        return
    facts = {'expevt': 0x820 if case['in_delay_slot'] else 0x800, 'spc': fault_addr - 2 if case['in_delay_slot'] else fault_addr,
             'ssr': sr, 'sgr': hex32(case['r15_before']), 'sr_in_handler': sr | SR_ENTRY_BITS, 'pc': vbr + 0x100}
    for key, value in facts.items():
        if hex32(expected[key]) != value:
            fail('fd_case', '%s %s is %s, entry table gives 0x%08X' % (ident, key, expected[key], value))
    if (hex32(expected['sr_in_handler']) & 0x80F0) != (sr & 0x80F0):
        fail('fd_case', ident + ' FD and IMASK must be unchanged')


def check_literals(data, pins, suite_text='', stage='none'):
    assert data['schema'] == 1 and data['fixture_id'] == 'dreamblast-sh4-float-breadth-literals-v1'
    forms = form_table(pins)
    items = data['literals']
    ids = [entry['id'] for entry in items]
    if len(set(ids)) != len(ids):
        fail('duplicate_literal_id', 'a literal id occurs twice')
    for entry in items:
        check_literal(entry, forms)
    counted = [entry for entry in items if 'pending' not in entry]
    pending = [entry for entry in items if 'pending' in entry]
    flush_total = sum(1 for entry in items if entry['group'] == PENDING_GROUP)
    groups = {entry['group'] for entry in items}
    if groups - set(GROUP_MINIMA) - {PENDING_GROUP}:
        fail('literal_group', 'unknown group %s' % sorted(groups - set(GROUP_MINIMA) - {PENDING_GROUP}))
    for group, minimum in GROUP_MINIMA.items():
        count = sum(1 for entry in counted if entry['group'] == group)
        if count < minimum:
            fail('group_minimum', '%s holds %d literals, expected at least %d' % (group, count, minimum))
    if len(counted) < TOTAL_MINIMUM:
        fail('group_minimum', 'only %d counted literals, expected at least %d' % (len(counted), TOTAL_MINIMUM))
    if flush_total < 4:
        fail('group_minimum', 'the flush-grid group holds %d literals, expected the manual example and three edges' % flush_total)
    cases = data['fd_cases']
    case_ids = [case['id'] for case in cases]
    if len(set(case_ids)) != len(case_ids) or len(cases) < FD_MINIMUM or not FD_REQUIRED <= set(case_ids):
        fail('fd_case', 'missing or duplicate entry cases: %s' % sorted(FD_REQUIRED - set(case_ids)))
    for case in cases:
        if not CITE.match(case['cite']) or not case['derivation'].strip():
            fail('fd_case', case['id'] + ' cite or derivation')
        check_fd_case(case)
    if stage in STAGES and suite_text:
        landed = STAGES[:STAGES.index(stage) + 1]
        for entry in pending:
            if entry['batch'].lower() in landed:
                fail('pending_landed', '%s is marked pending but its batch has landed' % entry['id'])
        for entry in counted:
            if entry['batch'].lower() in landed and entry['id'] not in suite_text:
                fail('literal_in_suite', '%s is not present in the literals suite' % entry['id'])
    return len(counted), len(pending), len(cases)


# ---- sweep -------------------------------------------------------------------------------------
def check_sweep(committed):
    count, size = sweep.check_bytes(committed)
    if size > 256 * 1024:
        fail('sweep', 'over the size bound')
    return count


# ---- source group ------------------------------------------------------------------------------
fp = load_module('float_pins', 'tests/test_float_pins.py')
PUBLIC_HEADER = 'include/dreamblast/dreamblast.h'
TOKEN_PATTERN = re.compile(r'(?<![A-Za-z0-9_])(' + '|'.join(re.escape(token) for token in fp.FORBIDDEN_TOKENS) + r')(?![A-Za-z0-9_])')


def check_host_float(texts):
    """Every text (code and comments) is free of the host floating-point tokens of the earlier float pin test."""
    for name, text in sorted(texts.items()):
        found = TOKEN_PATTERN.search(text)
        if found:
            fail('host_float', 'FAIL group=source file=%s token=%s' % (name, found.group(1)))
    return len(texts)


def strip_noise(text):
    """The text without comments, string and character literals and preprocessor lines; newlines are kept."""
    out = []
    i, n = 0, len(text)
    line_start = True
    while i < n:
        c = text[i]
        two = text[i:i + 2]
        if two == '/*':
            end = text.find('*/', i + 2)
            end = n if end < 0 else end + 2
            out.append(' ' + '\n' * text.count('\n', i, end))
            i = end
        elif two == '//':
            end = text.find('\n', i)
            i = n if end < 0 else end
        elif c in '"\'':
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == '\\' else 1
            out.append('0')
            i = j + 1
            line_start = False
        elif c == '#' and line_start:
            while i < n:
                end = text.find('\n', i)
                end = n if end < 0 else end
                out.append('\n' * text.count('\n', i, end))
                continued = text[i:end].rstrip().endswith('\\')
                i = end
                if not continued:
                    break
                i += 1
                out.append('\n')
        else:
            out.append(c)
            if c == '\n':
                line_start = True
            elif not c.isspace():
                line_start = False
            i += 1
    return ''.join(out)


def top_level_equals(text):
    depth = 0
    for i, c in enumerate(text):
        if c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
        elif c == '=' and depth == 0 and text[i - 1:i] not in ('=', '!', '<', '>', '+', '-', '*', '/', '%', '&', '|', '^') and text[i + 1:i + 2] != '=':
            return i
    return -1


def split_top_level(text, separator):
    pieces, depth, start = [], 0, 0
    for i, c in enumerate(text):
        if c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
        elif c == separator and depth == 0:
            pieces.append(text[start:i])
            start = i + 1
    pieces.append(text[start:])
    return pieces


def function_like(declaration):
    """A function declarator: an identifier directly followed by a parameter list (not a parenthesized pointer declarator)."""
    index = declaration.find('(')
    if index < 0:
        return False
    before = declaration[:index].rstrip()
    if not before or not (before[-1].isalnum() or before[-1] == '_'):
        return False
    after = declaration[index + 1:].lstrip()
    return not (after.startswith('*') or after.startswith('('))


def declaration_problem(statement):
    """None when the statement does not define a mutable object, otherwise the reason."""
    text = re.sub(r'\s+', ' ', statement).strip()
    words = re.findall(r'[A-Za-z_]\w*', text)
    if not words or words[0] in ('typedef', 'extern'):
        return None
    equals = top_level_equals(text)
    part = (text if equals < 0 else text[:equals]).strip()
    if function_like(part) or re.fullmatch(r'(?:struct|union|enum)(?: \w+)?(?: \{\})?', part):
        return None
    pieces = split_top_level(part, ',')
    specifier_const = re.search(r'\bconst\b', pieces[0].split('*')[0]) is not None
    for piece in pieces:
        if '*' in piece:
            tail = piece[piece.rindex('*') + 1:].lstrip()
            if re.match(r'(?:(?:volatile|restrict|_Atomic)\s+)*const\b', tail) is None:
                return 'a pointer object that is not const-qualified'
        elif not specifier_const:
            return 'an object that is not const-qualified'
    return 'ok'


def check_state(texts):
    """Rejects a non-const file-scope object definition and a non-const `static` object definition at any depth. Returns the
    number of constant object definitions accepted."""
    accepted = 0
    for name, text in sorted(texts.items()):
        clean = strip_noise(text)
        contexts, statement, paren, line, statement_line, seen = ['file'], [], 0, 1, 1, False
        for c in clean:
            top = contexts[-1]
            if c == '\n':
                line += 1
            if c == '{':
                if top in ('init', 'struct') or paren > 0:
                    contexts.append('init' if top == 'init' or paren > 0 else 'struct')
                    continue
                text_now = re.sub(r'\s+', ' ', ''.join(statement)).strip()
                equals = top_level_equals(text_now)
                head = text_now if equals < 0 else text_now[:equals]
                if equals >= 0:
                    contexts.append('init')
                elif function_like(head) or not re.search(r'\b(?:struct|union|enum)\b', head):
                    contexts.append('block')
                    statement, seen = [], False
                else:
                    contexts.append('struct')
                continue
            if c == '}':
                popped = contexts.pop() if len(contexts) > 1 else 'file'
                if contexts[-1] in ('file', 'block'):
                    if popped == 'block':
                        statement, seen = [], False
                    else:
                        statement.append(' {} ')
                continue
            if top not in ('file', 'block'):
                continue
            if c in '([':
                paren += 1
            elif c in ')]':
                paren = max(0, paren - 1)
            if c == ';' and paren == 0:
                text_now = ''.join(statement)
                if text_now.strip() and (top == 'file' or re.search(r'\bstatic\b', text_now)):
                    problem = declaration_problem(text_now)
                    if problem not in (None, 'ok'):
                        fail('state', 'FAIL group=source state file=%s line=%d declaration=%s (%s)' % (
                            name, statement_line, re.sub(r'\s+', ' ', text_now).strip(), problem))
                    if problem == 'ok':
                        accepted += 1
                statement, seen = [], False
                continue
            if not seen and not c.isspace():
                statement_line, seen = line, True
            statement.append(c)
    return accepted


# ---- controls ----------------------------------------------------------------------------------
def must_fail(reason, action):
    try:
        action()
    except AssertionError as error:
        assert str(error).startswith(reason + ':'), 'control %s was rejected for another reason: %s' % (reason, error)
        return 1
    raise AssertionError('control %s was not rejected' % reason)


def row_controls(pins, existing):
    controls = 0
    duplicated = copy.deepcopy(pins)
    duplicated['rows'][1] = copy.deepcopy(duplicated['rows'][0])
    controls += must_fail('duplicate_row', lambda: check_rows(duplicated, existing))
    overlapping = copy.deepcopy(pins)
    overlapping['rows'][1].update({'mask': '0xF00F', 'match': '0xF000', 'words': 256, 'variant_mask': '0x0000',
                                   'forms': [{'name': 'FADDX', 'extra': '0x0000', 'asm': 'FADD FR{m},FR{n}',
                                              'n_role': 'fpr_dest_and_left', 'm_role': 'fpr_right'}]})
    controls += must_fail('overlap_existing', lambda: check_rows(overlapping, existing))
    counted = copy.deepcopy(pins)
    counted['rows'][3]['words'] = 31
    controls += must_fail('wrong_count', lambda: check_rows(counted, existing))
    return controls


def word_controls(pins, stage, suite_text):
    swapped = copy.deepcopy(pins)
    entry = next(item for item in swapped['words'] if item['word'] == '0xF013')
    entry['n'], entry['m'] = entry['m'], entry['n']
    return must_fail('swapped_fields', lambda: check_words(swapped, stage, suite_text))


def literal_controls(data, pins):
    controls = 0

    def mutated(change):
        copy_data = copy.deepcopy(data)
        change(copy_data)
        return copy_data

    def first(copy_data, group):
        return next(entry for entry in copy_data['literals'] if entry['group'] == group)

    empty = mutated(lambda d: first(d, 'rounding').update({'cite': '  '}))
    controls += must_fail('empty_cite', lambda: check_literals(empty, pins))
    planning = mutated(lambda d: first(d, 'rounding').update({'cite': 'plan record 12'}))
    controls += must_fail('cite_pattern', lambda: check_literals(planning, pins))

    def perturb(d):
        entry = first(d, 'rounding')
        for key in entry['expected']['fr']:
            if int(key) == fields_of(form_table(pins)[entry['form']], hexval(entry['word']))[0]:
                entry['expected']['fr'][key] = '0x%08X' % (int(entry['expected']['fr'][key], 16) + 1)
                return
    one_ulp = mutated(perturb)
    controls += must_fail('literal_model_mismatch', lambda: check_literals(one_ulp, pins))

    def duplicate(d):
        d['literals'][1]['id'] = d['literals'][0]['id']
    controls += must_fail('duplicate_literal_id', lambda: check_literals(mutated(duplicate), pins))

    def unmark(d):
        del first(d, PENDING_GROUP)['variants']
    controls += must_fail('pending_unmarked', lambda: check_literals(mutated(unmark), pins))

    def stale_marker(d):
        entry = next(item for item in d['literals'] if item['id'] == 'flush-grid-edge-fdiv')
        entry['pending'] = PENDING_GROUP
    controls += must_fail('pending_landed', lambda: check_literals(mutated(stale_marker), pins, 'x', 'b'))

    def wrong_variant(d):
        entry = first(d, PENDING_GROUP)
        entry['variants']['after'] = entry['variants']['grid']
    controls += must_fail('variant_mismatch', lambda: check_literals(mutated(wrong_variant), pins))

    def wrong_spc(d):
        case = next(item for item in d['fd_cases'] if item['id'] == 'fd-slot-fadd-after-taken-branch')
        case['expected']['spc'] = case['fault_addr']
    controls += must_fail('fd_case', lambda: check_literals(mutated(wrong_spc), pins))
    return controls


def check_anchors(table, core, suite_text, digests):
    """table: (id, anchor, replacement, group[, case id]) rows of the lane; core: Core file name to text. Returns the anchor count."""
    ids = [row[0] for row in table]
    if len(set(ids)) != len(ids):
        fail('anchor_ids', 'a mutant id is used twice')
    if set(ids) != set(digests):
        fail('anchor_ids', 'the lane ids and the pinned digests differ: %s' % sorted(set(ids) ^ set(digests)))
    suite_groups = set(re.findall(r'\{"([a-z0-9-]+)", run_', suite_text)) if suite_text else None
    for row in table:
        ident, anchor, group = row[0], row[1], row[3]  # a row has four elements, or five when it names a case id
        if suite_groups is not None and group not in suite_groups:
            fail('anchor_group', '%s names group %s, which the literals suite does not have' % (ident, group))
        found = [(name, text.find(anchor)) for name, text in core.items() if anchor in text]
        count = sum(text.count(anchor) for text in core.values())
        if count == 0:
            fail('anchor_missing', '%s: the anchor does not occur in the Core' % ident)
        if count != 1:
            fail('anchor_duplicated', '%s: the anchor occurs %d times' % (ident, count))
        before = core[found[0][0]][:found[0][1]]
        line_prefix = before[before.rfind('\n') + 1:]
        if '//' in line_prefix or '/*' in line_prefix or re.match(r'\s*\*(\s|/|\Z)', line_prefix) is not None or before.rfind('/*') > before.rfind('*/'):
            fail('anchor_comment', '%s: the anchor sits inside a comment' % ident)
        if hashlib.sha256(anchor.encode('utf-8')).hexdigest() != digests[ident]:
            fail('anchor_digest', '%s: the anchor text differs from its pinned digest' % ident)
    return len(table)


def anchor_controls(table, core, suite_text, digests):
    first = table[0]
    shorter = [first[1][:-1], first[1][1:]]
    kept = [text for text in shorter if sum(item.count(text) for item in core.values()) == 1]
    assert kept, 'no edited anchor still matches exactly once'
    edited = [(first[0], kept[0], first[2], first[3])] + list(table[1:])
    duplicated = dict(core)
    duplicated['db_fpu.c'] = core['db_fpu.c'] + '\n' + first[1] + '\n'
    missing = [(first[0], 'no such anchor in the core', first[2], first[3])] + list(table[1:])
    comment = [(first[0], 'DN=1 operand rule', first[2], first[3])] + list(table[1:])
    controls = 0
    controls += must_fail('anchor_digest', lambda: check_anchors(edited, core, suite_text, digests))
    controls += must_fail('anchor_duplicated', lambda: check_anchors(table, duplicated, suite_text, digests))
    controls += must_fail('anchor_missing', lambda: check_anchors(missing, core, suite_text, digests))
    controls += must_fail('anchor_comment', lambda: check_anchors(comment, core, suite_text, digests))
    return controls


def oversize_sweep_check():
    """Runs `float_sweep --check` on a file one byte over the bound; returns (exit status, printed text)."""
    with tempfile.TemporaryDirectory(prefix='dreamblast-sweep-bound-') as scratch:
        path = Path(scratch) / 'oversize.inc'
        path.write_bytes(bytes(sweep.MAX_BYTES + 1))
        saved, printed = sys.argv, io.StringIO()
        sys.argv = ['float_sweep.py', '--check', str(path)]
        try:
            with contextlib.redirect_stdout(printed):
                status = sweep.main()
        finally:
            sys.argv = saved
    return status, printed.getvalue()


def sweep_controls(committed):
    changed = bytearray(committed)
    changed[len(changed) // 2] ^= 1
    controls = must_fail('sweep', lambda: check_sweep(bytes(changed)))
    # an oversize file is refused with the bound named, before any comparison with the regenerated bytes
    status, printed = oversize_sweep_check()
    assert status == 1 and printed == 'FAIL: float_sweep sweep: the include is over its 256 KiB bound\n', \
        'the oversize sweep input was not refused for its bound: %d %r' % (status, printed)
    return controls + 1


def source_controls(texts):
    """Four token injections and seven state probes, each judged by the real scan."""
    controls = 0
    for label, name, body, token in (('code', 'synthetic.c', 'int core(void) { double x = 0; return (int)x; }\n', 'double'),
                                     ('comment', 'synthetic.c', 'int core(void) { return 0; } /* fenv */\n/* float */\n', 'float'),
                                     ('include', 'synthetic.h', '#include <math.h>\n', 'math.h'),
                                     ('rounding', 'synthetic.c', 'int core(void) { return fesetround(0); }\n', 'fesetround')):
        probe = dict(texts)
        probe[name] = body
        try:
            check_host_float(probe)
        except AssertionError as error:
            assert str(error) == 'host_float: FAIL group=source file=%s token=%s' % (name, token), \
                'token control %s was rejected for another reason: %s' % (label, error)
            controls += 1
        else:
            raise AssertionError('token control %s was not rejected' % label)
    for source in ('unsigned counter;\n', 'static unsigned counter = 0U;\n', 'int step(void) {\n    static unsigned counter;\n    return 0;\n}\n'):
        controls += must_fail('state', lambda: check_state({'scratch.c': source}))
    for source, count in (('static const uint16_t table[2] = {1U, 2U};\n', 1),
                          ('static int helper(int x) {\n    return x + 1;\n}\n', 0),
                          ('uint32_t fpu_add(uint32_t a, uint32_t b, unsigned rounding);\n', 0),
                          ('struct machine {\n    unsigned counter;\n    uint32_t bank[8];\n};\n', 0)):
        assert check_state({'scratch.c': source}) == count, 'a constant or non-object form was judged wrongly: %r' % source
        controls += 1
    return controls


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('rows', 'words', 'literals', 'sweep', 'anchors', 'source', 'all'), default='all')
    parser.add_argument('--stage', choices=STAGES + ('none', 'auto'), default='none')
    options = parser.parse_args()
    pins = strict_json(read_text(PINS))
    core_rows = vec.decode_rows(read_text(ROOT / 'src/db_cpu.c'), 'core')
    stage = resolve_stage(options.stage, core_rows)
    existing = split_core(core_rows, pins)
    suite_text = read_text(C_SUITE) if C_SUITE.is_file() else ''
    controls = 0
    literals_checked = pending = fd_cases = sweep_records = source_files = 0
    if options.group in ('rows', 'all'):
        check_rows(pins, existing)
        check_stage(core_rows, pins, stage)
        controls += row_controls(pins, existing)
        if options.group == 'rows':
            print('PASS: float_breadth_pins group=rows stage=%s rows=%d' % (stage, len(pins['rows'])))
    if options.group in ('words', 'all'):
        check_words(pins, stage, suite_text)
        controls += word_controls(pins, 'none', suite_text)
        if options.group == 'words':
            print('PASS: float_breadth_pins group=words stage=%s words=%d' % (stage, len(pins['words'])))
    if options.group in ('literals', 'all'):
        data = strict_json(read_text(LITERALS))
        literals_checked, pending, fd_cases = check_literals(data, pins, suite_text, stage)
        controls += literal_controls(data, pins)
        if pending:
            print('PENDING: group=%s literals=%d expected value is the grid reading, waits for the batch that decodes its form; '
                  'not counted as passed' % (PENDING_GROUP, pending))
        if options.group == 'literals':
            print('PASS: float_breadth_pins group=literals literals=%d fd_cases=%d pending=%d' % (literals_checked, fd_cases, pending))
    if options.group in ('sweep', 'all'):
        committed = SWEEP.read_bytes()
        sweep_records = check_sweep(committed)
        controls += sweep_controls(committed)
        if options.group == 'sweep':
            print('PASS: float_breadth_pins group=sweep records=%d' % sweep_records)
    if options.group in ('anchors', 'all'):
        lane = load_module('float_mutation_lane', 'tests/test_float_mutation_lane.py')
        core = {name: read_text(ROOT / 'src' / name) for name in CORE_FILES}
        anchors = check_anchors(lane.MUTATIONS, core, suite_text, ANCHOR_DIGESTS)
        controls += anchor_controls(lane.MUTATIONS, core, suite_text, ANCHOR_DIGESTS)
        if options.group == 'anchors':
            print('PASS: float_breadth_pins group=anchors anchors=%d controls=4' % anchors)
    if options.group in ('source', 'all'):
        texts = {name: read_text(ROOT / name) for name in fp.core_source_files()}
        source_files = check_host_float(texts)
        state_texts = {name: text for name, text in texts.items() if name != PUBLIC_HEADER}
        objects = check_state(state_texts)
        assert objects > 0, 'the mutable-state scan accepted no constant object, so it is not looking at the Core'
        print('source baseline clean')
        source_controls_run = source_controls(texts)
        controls += source_controls_run
        assert source_controls_run == 11, 'ran %d source controls, expected 11' % source_controls_run
        if options.group == 'source':
            print('PASS: float_breadth_pins group=source source=%d constants=%d controls=%d' % (source_files, objects, source_controls_run))
    if options.group == 'all':
        expected = 3 + 1 + 8 + 2 + 4 + 11
        assert controls == expected, 'ran %d controls, expected %d' % (controls, expected)
        print('PASS: float_breadth_pins rows=%d words=%d literals=%d sweep=%d anchors=%d source=%d controls=%d' % (
            len(pins['rows']), len(pins['words']), literals_checked, sweep_records, anchors, source_files, controls))


if __name__ == '__main__':
    main()
