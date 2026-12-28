"""Pins for the single-precision float decode rows, instruction words and existing mutation anchors
(stdlib only, run as python3 -I with asserts on).

Group rows: the 20 pinned decode rows are well formed, mutually disjoint, disjoint from every existing row, and
their word counts and cumulative totals are computed from the masks and compared with the pinned numbers. With a
stage the Core row table must hold exactly the existing rows plus the pinned rows up to that stage.
Group words: every pinned instruction word is rebuilt from its row match and its field roles, rendered back to its
assembly text, and matched by exactly one row; the swapped-field control differs from the intended word.
Group source: no Core source (every tracked file under src and include/dreamblast) uses a host floating type, the math
or environment headers, or a host fused-multiply, NaN-test or rounding-mode routine; comments are read too.
Group api: the public revision is 6 and the public header digest equals the pinned one.
Group anchors: every exact-once anchor of the timer, paced and serial mutation lanes is pinned by lane, id and
digest, equals the live tables, and occurs exactly once in the Core text.
The pins are written before any Core row exists; a changed pin needs a recorded reason."""
import argparse
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import re

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
PINS = ROOT / 'tests/fixtures/sh4/float_pins.json'
BREADTH_PINS = ROOT / 'tests/fixtures/sh4/float_breadth_pins.json'
CORE_FILES = ('src/db_cpu.c', 'src/dreamblast.c', 'src/db_internal.h', 'src/db_fpu.c', 'src/db_boot.c')
SUITE = ROOT / 'tests/test_fpu_state.c'
PUBLIC_HEADER = 'include/dreamblast/dreamblast.h'
FORBIDDEN_TOKENS = ('float', 'double', 'math.h', 'fenv.h', 'fma', 'fmaf', 'fmal', 'isnan', 'isinf', 'fesetround',
                    'fegetround', 'nearbyint', 'rint')
STAGES = ('tracer', 'moves', 'transfers')
CUMULATIVE_ROWS = {'none': 154, 'tracer': 158, 'moves': 165, 'transfers': 174}
# Rows added after the transfers stage by the breadth batches (their own pin file): the Core holds the transfers stage plus the
# landed batches, so a cumulative count of 179, 181 or 182 means transfers plus batch a, b or c.
BREADTH_LANDED = {174: None, 179: 'a', 181: 'b', 182: 'c'}
BREADTH_BATCHES = ('a', 'b', 'c')
LANES = (('timer', 'tests/test_timer_metadata.py', 1), ('paced', 'tests/test_paced_metadata.py', 2),
         ('serial', 'tests/test_serial_metadata.py', 1))
PINNED_PROFILES = {'DB_ROW_SCENE', 'DB_ROW_PROGRAM'}
HEX = re.compile(r'0x[0-9A-F]{4}\Z')
ROLES = {'fixed', 'gpr_source', 'gpr_dest', 'gpr_address', 'gpr_index', 'fpr_dest', 'fpr_source',
         'fpr_dest_and_left', 'fpr_right'}
ROW_KEYS = {'stage', 'label', 'mask', 'match', 'n_role', 'm_role', 'asm', 'profiles', 'op', 'words'}
WORD_KEYS = {'asm', 'row', 'word', 'n', 'm', 'n_reg', 'm_reg'}
FILE_CAP = 4 * 1024 * 1024


def load_module(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


vec = load_module('vectors', 'tools/vectors.py')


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


# ---- rows --------------------------------------------------------------------------------------
def pinned_rows(pins, through=None):
    """Pinned rows as decode-row dictionaries, stages up to and including `through` (all when None)."""
    if through is None:
        allowed = STAGES
    elif through == 'none':
        allowed = ()
    else:
        allowed = STAGES[:STAGES.index(through) + 1]
    rows = []
    for item in pins['rows']:
        if item['stage'] in allowed:
            rows.append({'mask': hexval(item['mask']), 'match': hexval(item['match']), 'profiles': set(item['profiles']),
                         'op': item['op'], 'label': item['label'], 'stage': item['stage']})
    return rows


def breadth_rows(breadth, through=None):
    """Decode rows of the breadth pin file for the batches up to and including `through` (none when None)."""
    allowed = () if through is None else BREADTH_BATCHES[:BREADTH_BATCHES.index(through) + 1]
    return [{'mask': hexval(item['mask']), 'match': hexval(item['match']), 'profiles': set(item['profiles']),
             'op': item['op'], 'label': item['label'], 'stage': 'breadth-' + item['batch']}
            for item in breadth['rows'] if item['batch'] in allowed]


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


def check_rows(pins, existing):
    items = pins['rows']
    assert pins['schema'] == 1
    if len(items) != 20:
        fail('row_count', '%d pinned rows, expected 20' % len(items))
    labels = [item['label'] for item in items]
    for item in items:
        if set(item) != ROW_KEYS:
            fail('row_keys', item.get('label'))
        if item['n_role'] not in ROLES or item['m_role'] not in ROLES:
            fail('row_role', item['label'])
        if sorted(item['profiles']) != sorted(PINNED_PROFILES) or item['op'] != 'DB_OP_FPU':
            fail('row_profile', item['label'])
        mask, match = hexval(item['mask']), hexval(item['match'])
        if match & ~mask & 0xFFFF:
            fail('row_match', item['label'])
        # A placeholder must sit behind the register prefix its role names.
        for field, role in (('n', item['n_role']), ('m', item['m_role'])):
            prefix = {'gpr': 'R', 'fpr': 'FR'}.get(role[:3])
            placeholder = '{%s}' % field
            if role == 'fixed':
                if placeholder in item['asm']:
                    fail('row_role', item['label'] + ' fixed field appears in the text')
            elif prefix is None or ('%s%s' % (prefix, placeholder) not in item['asm']):
                fail('row_role', '%s %s role does not match the text' % (item['label'], field))
            # A fixed field must be covered by the mask, a register field must be free.
            covered = (mask >> (8 if field == 'n' else 4)) & 15
            if (role == 'fixed') != (covered == 15) or covered not in (0, 15):
                fail('row_role', '%s %s role against mask' % (item['label'], field))
    if len(set(labels)) != len(labels):
        fail('duplicate_row', 'a label occurs twice')
    rows = pinned_rows(pins)
    if len({row_key(row) for row in rows}) != len(rows):
        fail('duplicate_row', 'a mask and match occurs twice')
    per_stage = {stage: [row for row in rows if row['stage'] == stage] for stage in STAGES}
    if [len(per_stage[stage]) for stage in STAGES] != [4, 7, 9]:
        fail('stage_rows', 'stages hold %s rows, expected 4, 7 and 9' % [len(per_stage[s]) for s in STAGES])
    try:
        vec.row_profile_coverage(rows, 'float')
    except vec.VectorRefusal as error:
        fail('overlap_pinned', str(error))
    try:
        vec.row_profile_coverage(list(existing) + rows, 'float')
    except vec.VectorRefusal as error:
        fail('overlap_existing', str(error))
    # Counts computed from the masks, never copied from the Core.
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
    cumulative = []
    total_added = 0
    for stage in STAGES:
        cumulative.extend(per_stage[stage])
        pin = pins['stages'][stage]
        added = sum(word_count(row) for row in per_stage[stage])
        counts = coverage_counts(list(existing) + cumulative)
        expected = (len(per_stage[stage]), added, len(existing) + len(cumulative), counts['scene'], counts['program'], counts['diagnostic'])
        pinned = (pin['rows'], pin['words'], pin['cumulative_rows'], pin['cumulative_scene_words'],
                  pin['cumulative_program_words'], pin['cumulative_diagnostic_words'])
        if expected != pinned:
            fail('wrong_total', 'stage %s computes %s, pins %s' % (stage, expected, pinned))
        total_added += added
        if (counts['scene'] - base_counts['scene'], counts['program'] - base_counts['program']) != (total_added, total_added):
            fail('wrong_total', 'stage %s deltas do not add up' % stage)
        if pin['cumulative_rows'] != CUMULATIVE_ROWS[stage]:
            fail('wrong_total', 'stage %s cumulative rows' % stage)


def split_core(core_rows, pins, breadth):
    """Existing rows are the Core rows that are neither pinned rows nor breadth rows."""
    pinned = {row_key(row) for row in pinned_rows(pins) + breadth_rows(breadth, 'c')}
    return [row for row in core_rows if row_key(row) not in pinned]


def resolve_stage(stage, core_rows):
    if stage != 'auto':
        return stage
    for name, count in CUMULATIVE_ROWS.items():
        if count == len(core_rows):
            return name
    if len(core_rows) in BREADTH_LANDED:
        return 'transfers'
    fail('stage', 'the Core holds %d rows, expected one of %s' % (
        len(core_rows), sorted(set(CUMULATIVE_ROWS.values()) | set(BREADTH_LANDED))))


def check_stage(core_rows, pins, breadth, stage, landed):
    """The Core rows are the existing rows, the pinned rows through `stage` and the breadth rows through batch `landed`."""
    existing = split_core(core_rows, pins, breadth)
    extra = breadth_rows(breadth, landed)
    if (landed is None) != (len(extra) == 0) or (landed is not None and stage != 'transfers'):
        fail('stage', 'breadth batch %s needs the transfers stage' % landed)
    expected = existing + pinned_rows(pins, stage) + extra
    if len(existing) != pins['baseline']['rows'] or rows_digest(existing) != pins['baseline']['rows_sha256']:
        fail('stage', 'the Core rows other than the pinned rows differ from the existing rows')
    live = sorted(row_key(row) for row in core_rows)
    if live != sorted(row_key(row) for row in expected):
        fail('stage', 'the Core row table is not the existing rows plus the pinned rows through stage ' + stage)
    if len(core_rows) != CUMULATIVE_ROWS[stage] + len(extra):
        fail('stage', 'row count %d for stage %s' % (len(core_rows), stage))


# ---- words -------------------------------------------------------------------------------------
def register_name(role, number):
    if role == 'fixed':
        return None
    return ('FR%d' if role.startswith('fpr') else 'R%d') % number


def check_words(pins, stage, suite_text):
    rows = {item['label']: item for item in pins['rows']}
    pinned = pinned_rows(pins)
    seen = {}
    for entry in pins['words']:
        if set(entry) - {'writes', 'swapped_control_for'} != WORD_KEYS:
            fail('word_keys', entry.get('asm'))
        row = rows[entry['row']]
        word, n, m = hexval(entry['word']), entry['n'], entry['m']
        mask, match = hexval(row['mask']), hexval(row['match'])
        if not (type(n) is int and type(m) is int and 0 <= n < 16 and 0 <= m < 16):
            fail('word_fields', entry['asm'])
        rebuilt = match | (n << 8) | (m << 4)
        if (rebuilt & mask) != match or ((n << 8) | (m << 4)) & mask:
            fail('word_fields', '%s puts a field inside the fixed bits' % entry['asm'])
        if rebuilt != word:
            swapped = match | (m << 8) | (n << 4)
            fail('swapped_fields' if swapped == word else 'word_fields',
                 '%s: n=%d m=%d rebuild to 0x%04X, pinned 0x%04X' % (entry['asm'], n, m, rebuilt, word))
        for shift, value, role in ((8, n, row['n_role']), (4, m, row['m_role'])):
            if role != 'fixed' and (word >> shift) & 15 != value:
                fail('word_fields', entry['asm'])
        owners = [item['label'] for item, row_ in zip(pins['rows'], pinned) if word & row_['mask'] == row_['match']]
        if owners != [entry['row']]:
            fail('word_owner', '%s is matched by %s' % (entry['asm'], owners))
        n_reg, m_reg = register_name(row['n_role'], n), register_name(row['m_role'], m)
        if (entry['n_reg'], entry['m_reg']) != (n_reg, m_reg):
            fail('word_fields', '%s registers %s/%s, roles give %s/%s' % (entry['asm'], entry['n_reg'], entry['m_reg'], n_reg, m_reg))
        if row['asm'].format(n=n, m=m) != entry['asm']:
            fail('word_text', '%s renders as %s' % (entry['asm'], row['asm'].format(n=n, m=m)))
        if 'writes' in entry and entry['writes'] != register_name('fpr_dest', n):
            fail('word_fields', '%s writes %s' % (entry['asm'], register_name('fpr_dest', n)))
        seen[word] = entry
    if len(seen) != len(pins['words']):
        fail('word_keys', 'a pinned word occurs twice')
    control = [entry for entry in pins['words'] if 'swapped_control_for' in entry]
    if len(control) != 1:
        fail('word_control', 'exactly one swapped-field control is pinned')
    intended = seen[hexval(control[0]['swapped_control_for'])]
    if hexval(control[0]['word']) == hexval(intended['word']) or control[0]['row'] != intended['row'] or (
            control[0]['n'], control[0]['m']) != (intended['m'], intended['n']) or control[0]['writes'] == intended['writes']:
        fail('word_control', 'the swapped control must differ from the intended word and write the other register')
    if stage in STAGES:
        for entry in pins['words']:
            if re.search(r'0[xX]%04X\b' % hexval(entry['word']), suite_text, re.IGNORECASE) is None:
                fail('word_in_suite', '%s (%s) is not a hexadecimal literal of the float state suite' % (entry['word'], entry['asm']))


# ---- anchors -----------------------------------------------------------------------------------
def live_anchors():
    live, texts = {}, {}
    for lane, relative, anchor_index in LANES:
        module = load_module('lane_' + lane, relative)
        for item in module.MUTATIONS:
            key = (lane, item[0])
            assert key not in live, 'duplicate mutation id in lane ' + lane
            live[key] = hashlib.sha256(item[anchor_index].encode('utf-8')).hexdigest()
            texts[key] = item[anchor_index]
    return live, texts


def core_texts():
    return [read_text(ROOT / name) for name in CORE_FILES if (ROOT / name).is_file()]


def check_anchors(pins, live, texts, cores):
    pinned = {}
    for entry in pins['anchors']:
        key = (entry['lane'], entry['id'])
        if key in pinned:
            fail('anchor_pins', 'duplicate pin %s' % (key,))
        pinned[key] = entry['sha256']
    for key in sorted(set(pinned) - set(live)):
        fail('anchor_missing', 'pinned anchor %s/%s is not in the live table' % key)
    for key in sorted(set(live) - set(pinned)):
        fail('anchor_unpinned', 'live anchor %s/%s is not pinned' % key)
    for key, digest in sorted(pinned.items()):
        if live[key] != digest:
            fail('anchor_changed', 'anchor %s/%s text differs from its pinned digest' % key)
        found = sum(text.count(texts[key]) for text in cores)
        if found != 1:
            fail('anchor_count', 'anchor %s/%s occurs %d times in the Core, expected 1' % (key[0], key[1], found))


def check_suite_rows(pins, suite_text):
    if not suite_text:
        return
    block = re.search(r'pinned_rows\[20\]\[2\] = \{(.*?)\};', suite_text, re.S)
    if not block:
        fail('suite_rows', 'the refusal sweep table pinned_rows is missing from the state suite')
    found = re.findall(r'\{UINT16_C\(0x([0-9A-F]{4})\), UINT16_C\(0x([0-9A-F]{4})\)\}', block.group(1))
    expected = [(row['mask'][2:], row['match'][2:]) for row in pins['rows']]
    if found != expected:
        fail('suite_rows', 'the sweep table differs from the pinned row masks and matches')


def core_source_files():
    names = []
    for folder, suffixes in (('src', ('.c', '.h')), ('include/dreamblast', ('.h',))):
        names += sorted(str(path.relative_to(ROOT)) for path in (ROOT / folder).rglob('*') if path.suffix in suffixes)
    assert 'src/db_cpu.c' in names and PUBLIC_HEADER in names, 'source_files: the Core file list is incomplete'
    return names


def check_source(texts):
    pattern = re.compile(r'(?<![A-Za-z0-9_])(' + '|'.join(re.escape(token) for token in FORBIDDEN_TOKENS) +
                         r')(?![A-Za-z0-9_])')
    for name, text in sorted(texts.items()):
        found = pattern.search(text)
        if found:
            fail('host_float', '%s uses the forbidden token %s' % (name, found.group(1)))


def api_facts(header_text):
    match = re.search(r'#define\s+DB_API_REVISION\s+UINT32_C\((\d+)\)', header_text)
    assert match, 'api_revision: DB_API_REVISION not found'
    return int(match.group(1)), hashlib.sha256(header_text.encode('utf-8')).hexdigest()


def check_api(pins, header_text):
    revision, digest = api_facts(header_text)
    if revision != pins['api']['revision']:
        fail('api_revision', 'DB_API_REVISION is %d, pinned %d' % (revision, pins['api']['revision']))
    if digest != pins['api']['header_sha256']:
        fail('api_header', 'the public header digest %s differs from the pinned digest' % digest)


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
    overlapping['rows'][1].update({'mask': '0xF00F', 'match': '0x6003', 'words': 256})
    controls += must_fail('overlap_existing', lambda: check_rows(overlapping, existing))
    counted = copy.deepcopy(pins)
    counted['rows'][3]['words'] = 255
    controls += must_fail('wrong_count', lambda: check_rows(counted, existing))
    return controls


def stage_controls(pins, breadth, existing):
    """A Core that holds the transfers stage and batch a but misses one breadth row must fail the stage check."""
    complete = list(existing) + pinned_rows(pins, 'transfers') + breadth_rows(breadth, 'a')
    check_stage(complete, pins, breadth, 'transfers', 'a')
    return must_fail('stage', lambda: check_stage(complete[:-1], pins, breadth, 'transfers', 'a'))


def word_controls(pins, stage, suite_text):
    controls = 0
    swapped = copy.deepcopy(pins)
    entry = next(item for item in swapped['words'] if item['word'] == '0xF010')
    entry['n'], entry['m'] = entry['m'], entry['n']
    controls += must_fail('swapped_fields', lambda: check_words(swapped, stage, suite_text))
    return controls


def anchor_controls(pins, live, texts, cores):
    controls = 0
    removed = dict(live)
    del removed[('timer', 'vector-offset')]
    controls += must_fail('anchor_missing', lambda: check_anchors(pins, removed, texts, cores))
    anchor = texts[('timer', 'vector-offset')]
    controls += must_fail('anchor_count', lambda: check_anchors(pins, live, texts, cores + [anchor]))
    return controls


def source_controls(texts):
    controls = 0
    base = 'int core(void) { return 0; }\n'
    for token in FORBIDDEN_TOKENS:
        for form in ('code', 'comment'):
            body = (token + ' x;\n') if form == 'code' else ('/* ' + token + ' */\n')
            probe = dict(texts)
            probe['synthetic.c'] = base + body
            controls += must_fail('host_float', lambda: check_source(probe))
    return controls


def api_controls(pins, header_text):
    controls = 0
    revised = header_text.replace('DB_API_REVISION UINT32_C(%d)' % pins['api']['revision'],
                                  'DB_API_REVISION UINT32_C(%d)' % (pins['api']['revision'] + 1), 1)
    assert revised != header_text, 'control setup: revision text not found'
    controls += must_fail('api_revision', lambda: check_api(pins, revised))
    controls += must_fail('api_header', lambda: check_api(pins, header_text + ' '))
    return controls


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('rows', 'words', 'anchors', 'source', 'api', 'all'), default='all')
    parser.add_argument('--stage', choices=STAGES + ('none', 'auto'), default='none')
    options = parser.parse_args()
    pins = strict_json(read_text(PINS))
    breadth = strict_json(read_text(BREADTH_PINS))
    core_text = read_text(ROOT / 'src/db_cpu.c')
    core_rows = vec.decode_rows(core_text, 'core')
    stage = resolve_stage(options.stage, core_rows)
    existing = split_core(core_rows, pins, breadth)
    landed = BREADTH_LANDED.get(len(core_rows))
    suite_text = read_text(SUITE) if SUITE.is_file() else ''
    controls = 0
    if options.group in ('rows', 'all'):
        check_rows(pins, existing)
        check_stage(core_rows, pins, breadth, stage, landed)
        controls += row_controls(pins, existing)
        controls += stage_controls(pins, breadth, existing)
        if options.group == 'rows':
            print('GROUP rows pass stage=%s' % stage)
    if options.group in ('words', 'all'):
        check_words(pins, stage, suite_text)
        check_suite_rows(pins, suite_text)
        edited = suite_text.replace('UINT16_C(0x406A)}', 'UINT16_C(0x406B)}', 1)
        controls += must_fail('suite_rows', lambda: check_suite_rows(pins, edited))
        controls += word_controls(pins, 'none', suite_text)
        if options.group == 'words':
            print('GROUP words pass stage=%s' % stage)
    if options.group in ('anchors', 'all'):
        live, texts = live_anchors()
        cores = core_texts()
        check_anchors(pins, live, texts, cores)
        controls += anchor_controls(pins, live, texts, cores)
        if options.group == 'anchors':
            print('GROUP anchors pass')
    if options.group in ('source', 'all'):
        texts = {name: read_text(ROOT / name) for name in core_source_files()}
        check_source(texts)
        controls += source_controls(texts)
        if options.group == 'source':
            print('GROUP source pass files=%d' % len(texts))
    if options.group in ('api', 'all'):
        header_text = read_text(ROOT / PUBLIC_HEADER)
        check_api(pins, header_text)
        controls += api_controls(pins, header_text)
        if options.group == 'api':
            print('GROUP api pass')
    if options.group == 'all':
        expected = 8 + 2 * len(FORBIDDEN_TOKENS) + 2
        assert controls == expected, 'ran %d controls, expected %d' % (controls, expected)
        print('PASS: float_pins rows=%d anchors=%d words=%d source=%d api=%d controls=%d' % (
            len(pins['rows']), len(pins['anchors']), len(pins['words']), len(texts), len(pins['api']) - 1, controls))


if __name__ == '__main__':
    main()
