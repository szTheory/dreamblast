"""Check the Holly and SPG literal table (stdlib only, run as python3 -I with asserts on).

Group table (portable): tests/fixtures/sh4/holly_literals.json is loaded with a duplicate-key-refusing loader and every
row is linted: exact header and row field sets, the pinned claim sentence and lineage definition, known source keys with
one locator per key, grade rules, the two-lineage rule for the vblank-in and vblank-out rows, emulator keys never
standing alone, conflict rows leaving the slice, asymmetric line pairs, aligned addresses inside the two register
windows, reused timer row ids, and the three phrases the table must never assert. Counted planted-wrong controls each
mutate a copy of the table and must be refused for their own reason.
Group model (portable): the schedule model self-test runs inside this suite, the model must read exactly the clock, wrap
and anchor rows of the table, a table with the wrap row changed must fail the self-test, and the model text must import
nothing but json, hashlib or pathlib and carry no real-number token.
Group gate (portable): the stop rule gate block of the table is applied to bit 3 and bit 4 and its verdict is recomputed from
the per-bit key lists and read modes, the in-slice conflict list, the admitted corpus list and the fresh-context
re-derivation record; a typed verdict that differs from the recomputation is refused. The unchanged profile strings of
the three profiles are compared by digest with the source text. Counted planted controls mutate a passing reference.
Group suite (portable): every tagged constant and expected-row table of tests/test_holly_state.c is compared with the table
row it names (or carries a derived tag with its arithmetic), the event offsets of the guest pairs agree three ways (the C
constant, a value recomputed here from the table rows and the independent model), and no guest pair has in equal to out.
Group words (portable): the guest word arrays of the suite match the digests of tests/fixtures/sh4/holly.json, every
instruction word matches a decode row, the record carries the deferral of the local-tier assembler crosscheck, and the video
profile string keeps every declared token. Counted planted controls mutate copies of the suite text, the record or the model.
Group stops-table (portable): tests/fixtures/sh4/holly_stops.json lists every access outside the modelled slice with the stop the
Core source produces, the producing function, its status and the case id the test groups print. The lint reads the row fields
strictly, derives the stop class from the address, width and profile with the Holly word list parsed from the Core source, checks
that each cited function occurs in its file and that the PAL VBLANK_INT row stops at its later SPG_LOAD store, and covers the
three older profiles. Counted planted controls each mutate a copy of the table.
Group mutants-table (portable): tests/fixtures/sh4/holly_mutants.json names the retained mutants of the Core with exact-once
anchors (existing code) or pending anchors (code that later work adds), a group, a case and a non-equivalence reason, plus the
excluded equivalents; tests/fixtures/sh4/holly_asymmetry.json carries the guest pair, LOAD column, mask, IMASK and sentinel data,
which the lint compares with the parsed arrays and row tables of tests/test_holly_state.c and refuses on any disagreement, on
equal in and out lines, on a rounding mutant bound to a column count that is a multiple of three, on duplicated mask or IMASK
values and on a uniform sentinel set outside the named exemptions. Counted planted controls mutate copies of both tables.
Other groups are added by later work; --group provenance runs every group that exists.
The table says what each value rests on; the C suite and the schedule model read the same file."""
import argparse
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
TABLE = ROOT / 'tests/fixtures/sh4/holly_literals.json'
TIMER_TABLE = ROOT / 'tests/fixtures/sh4/timer_literals.json'
READ_BOUND = 1048576
RIGHTS = {'code': 'original-local-authorized', 'assets': 'none', 'redistribution': 'not-authorized-pending-owner-decision'}
RECORD_KEYS = {'schema', 'fixture_id', 'profile', 'sources', 'word_arrays', 'decode_table', 'controls', 'video_profile_tokens',
               'rights_status', 'independence_limit', 'declared_simplifications', 'local_encoding_crosscheck', 'tiers'}
EXPECTED_TABLE_CONTROLS = 14
EXPECTED_MODEL_CONTROLS = 10
EXPECTED_GATE_CONTROLS = 9
EXPECTED_SUITE_CONTROLS = 5
EXPECTED_WORDS_CONTROLS = 6
C_SUITE = ROOT / 'tests/test_holly_state.c'
C_PROBE = ROOT / 'tests/test_holly_probe.c'
RECORD = ROOT / 'tests/fixtures/sh4/holly.json'
TIMER_RECORD = ROOT / 'tests/fixtures/sh4/timer.json'
SYSTEM_TABLE = ROOT / 'tests/fixtures/sh4/system_literals.json'
TIMER_METADATA = ROOT / 'tests/test_timer_metadata.py'
VIDEO_TOKENS = ('SPG-time-synthetic', 'SPG-wrap-declared', 'Holly-sources-other-than-vblank', 'interlace-PAL', 'HBlank',
                'SPG-STATUS-bits-10-31', 'SPG-reset-values', 'spurious-INTEVT-0')
SCENE_ONLY_TOKENS = ('Holly-INTC', 'VBlank')
SIMPLIFICATION_IDS = ['clock', 'wrap', 'anchor', 'tie-order', 'no-latency', 'reset-clears-holly-state']
PLANTED_NAMES = ['planted-suite-constant-changed', 'planted-suite-untagged-row', 'planted-suite-unknown-row-name',
                 'planted-suite-pair-equal', 'planted-model-offset-differs', 'planted-words-digest-changed',
                 'planted-words-core-tag-removed', 'planted-token-removed', 'planted-crosscheck-deferral-removed',
                 'planted-controls-inventory-short', 'planted-simplification-removed']
VIDEO_PATTERN = r'if \(video\) profile\.unsupported = "([^"]*)";'
DEFINE_ROW = re.compile(r'^#define (SUITE_\w+) +(.*?)\s*(?:/\*\s*(.*?)\s*\*/)?\s*$', re.M)
TABLE_HEAD = re.compile(r'static const \w+ (\w+_rows)\[[^\]]*\]\s*=\s*\{')
HEX_LITERAL = re.compile(r'UINT(?:16|32|64)_C\((0x[0-9A-Fa-f]+)\)')
DEC_LITERAL = re.compile(r'UINT64_C\(([0-9]+)\)')
KEBAB_TOKEN = re.compile(r'(?<![A-Za-z0-9_-])[a-z][a-z0-9]*(?:-[a-z0-9]+)+(?![A-Za-z0-9_-])')
EVENT_CONSTANTS = {'SUITE_OFFSET_OUT_A': ('A', 'out', 0), 'SUITE_OFFSET_IN_A': ('A', 'in', 0), 'SUITE_OFFSET_IN_A2': ('A', 'in', 1),
                   'SUITE_OFFSET_IN_A3': ('A', 'in', 2), 'SUITE_OFFSET_IN_B': ('B', 'in', 0), 'SUITE_OFFSET_OUT_A3': ('A', 'out', 2),
                   'SUITE_OFFSET_OUT_A4': ('A', 'out', 3), 'SUITE_OFFSET_IN_C': ('C', 'in', 0),
                   'SUITE_OFFSET_OUT_A2': ('A', 'out', 1), 'SUITE_OFFSET_IN_A4': ('A', 'in', 3), 'SUITE_OFFSET_IN_B2': ('B', 'in', 1),
                   'SUITE_OFFSET_IN_B3': ('B', 'in', 2), 'SUITE_OFFSET_IN_B4': ('B', 'in', 3)}
SOURCE_FILE = ROOT / 'src/dreamblast.c'
CLAIM_LABEL = 'community-grade shared lineage, no hardware measurement'
GATE_KEYS = {'rule', 'lineage_reading', 'claim_label', 'bits', 'corroboration', 'conflicts_in_slice', 'conflicts_out_of_slice',
             'corpus_considered', 'corpus_admitted', 'rederivation', 'verdict', 'verdict_reason', 'owner_checkpoint'}
GATE_BITS = {'bit3': 'bit3-vblank-in', 'bit4': 'bit4-vblank-out'}
CORPUS_RIGHTS = frozenset(['unlicensed', 'copyleft-cite-only', 'no-vblank-example', 'unknown'])
CHECKPOINT_FOR = {'PASSED': 'not-triggered', 'STOPPED': 'triggered', 'PENDING': 'pending'}
FRESH = 'fresh-context-subagent'
PROFILE_PATTERNS = (
    ('scene', r'strcmp\(profile\.id, DB_SCENE_PROFILE_ID\) == 0\) \{\s*profile\.unsupported = "([^"]*)";'),
    ('program', r'strcmp\(profile\.id, DB_PROGRAM_PROFILE_ID\) == 0\) \{(?:\s*/\*.*?\*/)?\s*profile\.unsupported = "([^"]*)";'),
    ('diagnostic', r'\} else \{\s*profile\.unsupported = "([^"]*)";'),
)
SCENE_PATTERN = PROFILE_PATTERNS[0][1]
MODEL = ROOT / 'tools/spg_model.py'
MODEL_TEST = ROOT / 'tests/test_holly_model.py'
# Fragment-built so that this file does not match the scan it applies to the model text.
MODEL_FORBIDDEN = ('fl' + 'oat', 'ma' + 'th')
MODEL_ALLOWED_IMPORT = re.compile(r'(import|from) (json|hashlib|pathlib)\b')
MODEL_ANY_IMPORT = re.compile(r'(import|from) ')
CLAIM = ('agrees with community-grade sources sharing a reverse-engineering lineage plus the Renesas manual; '
         'no hardware measurement')
NOT_CLAIMED = ['hardware accurate', 'cycle accurate', '59.94 Hz']
LINEAGES = {
    'status': 'declared',
    'keys': {'A': ['C', 'N', 'L', 'K'], 'B': ['M', 'F', 'W', 'X'], 'V': ['R']},
    'text': ('Lineage A is the community reverse-engineering pages and the operating system and SDK drivers that cite each '
             'other plus the register test program by the author of the first page. Lineage B is the emulator authors, used '
             'only to corroborate. Lineage V is the vendor manual and covers the SH-4 half only. This grouping is a project '
             'definition and is itself declared; independence between lineages is not proven.'),
}
LINEAGE_A = frozenset(LINEAGES['keys']['A'])
LINEAGE_B = frozenset(LINEAGES['keys']['B'])
PRIMARY = frozenset(['C', 'N', 'L', 'K', 'R'])
SOURCE_KEYS = frozenset(['C', 'N', 'L', 'K', 'R', 'M', 'F', 'W', 'X', 'declared'])
GRADES = ('vendor', 'community-2+', 'community-1', 'declared')
HEADER_KEYS = {'schema', 'claim', 'not_claimed', 'independence_limit', 'lineages', 'sources', 'grades', 'literals', 'gate',
               'baseline', 'red_run'}
RED_RUN_KEYS = {'recorded_against', 'core_source_sha256', 'sha256_role', 'command', 'exit_code', 'printed', 'meaning'}
ROW_KEYS = {'id', 'derived', 'subject', 'fact', 'grade', 'source_keys', 'locators', 'value', 'in_slice', 'conflict',
            'stop_test', 'reuses', 'note'}
SOURCE_ENTRY_KEYS = {'title', 'revision', 'role', 'lineage', 'rights', 'read'}
LOCATOR_KEYS = {'key', 'document', 'anchor', 'revision'}
SUBJECTS = frozenset(['register-address', 'bit3', 'bit4', 'field', 'semantics', 'delivery', 'clock', 'schedule', 'guest',
                      'control', 'conflict'])
WINDOWS = ((0xA05F6800, 0xA05F6FFF), (0xA05F8000, 0xA05F8FFF))
# The derived names the table must keep; removing one is a failure.
REQUIRED = (
    'addr-istnrm', 'addr-istext', 'addr-isterr', 'addr-iml2-nrm', 'addr-iml4-nrm', 'addr-iml6-nrm',
    'addr-spg-vblank-int', 'addr-spg-load', 'addr-spg-status', 'addr-fb-r-ctrl', 'bit3-vblank-in', 'bit4-vblank-out',
    'vint-field-in-low', 'vint-field-out-high', 'load-field-hcount-low', 'load-field-vcount-high',
    'status-field-line-low', 'iml-nrm-bits-3-4-only', 'ist-write-one-clears', 'ist-write-zero-keeps',
    'ist-ext-err-write-ignored', 'ist-latch-while-masked', 'ist-event-coalesces', 'irl-iml6-level6-intevt-320',
    'irl-iml4-level4-intevt-360', 'irl-iml2-level2-intevt-3a0', 'irl-pure-function', 'irl-highest-level-wins',
    'accept-level-above-imask', 'accept-imask-unchanged', 'accept-saves-and-vector', 'reenter-uncleared-source',
    'irl-wins-tie-with-tmu0', 'tmu-before-spg-order', 'clock-pixel-27mhz', 'clock-iclk-200mhz',
    'retired-is-one-iclk', 'wrap-count-plus-one', 'anchor-load-store-plus-one', 'event-time-ceiling-integer',
    'event-at-line-start', 'status-before-load-zero', 'status-line-closed-form', 'status-latch-same-retired',
    'frame-period-declared', 'distance-out21-in520-499-lines', 'distance-out21-in260-239-lines', 'guest-load-vga',
    'guest-vint-pair-a', 'guest-vint-pair-b', 'guest-iml6-bit3', 'guest-ist-clear-bit3', 'guest-ist-clear-both',
    'guest-fb-r-ctrl-store', 'symmetric-trap', 'conflict-vblank-int-reset', 'conflict-status-bits-11-13',
    'conflict-control-bits-7-6', 'conflict-bit5-naming', 'conflict-interlace-line-rule',
    'fb-r-ctrl-bit23-clock', 'progressive-class-vcount-524', 'guest-load-859-columns', 'guest-vint-pair-d',
    'scanout-vga-fb-r-ctrl-low', 'scanout-vga-fb-r-size', 'scanout-vga-fb-w-ctrl', 'scanout-rgb555-k-bit'
)
# Fragment-built so that this file does not match what the public scan forbids.
LEAK = re.compile('|'.join([r'\b[A-Z]{2,8}-' + r'[0-9]{2}\b', r'\bD-' + r'[0-9]{2}-[0-9]{2}\b', 'crit' + 'erion', 'addend' + 'um',
                            r'[.]plan' + 'ning', '/(Users|home)' + '/']))
PHRASES = re.compile(r'hardware accurate|cycle[- ]accurate|59\.94 Hz')
KEBAB = re.compile(r'[a-z0-9]+(?:-[a-z0-9]+)*')


class TableError(Exception):
    """The message is the stable reason; detail names the row."""

    def __init__(self, reason, detail=''):
        super().__init__(reason)
        self.reason = reason
        self.detail = detail


def bounded(path):
    with open(path, 'rb') as stream:
        data = stream.read(READ_BOUND + 1)
    assert len(data) <= READ_BOUND, 'input over its byte bound: ' + str(path)
    return data


def strict_json(data):
    def pairs(items):
        result = {}
        for key, value in items:
            assert key not in result, 'duplicate JSON key: ' + key
            result[key] = value
        return result

    def constant(_):
        raise AssertionError('non-finite JSON number')
    return json.loads(data.decode('utf-8'), object_pairs_hook=pairs, parse_constant=constant)


def strings(value, skip=()):
    """Every string inside a JSON value, however nested."""
    if isinstance(value, str):
        yield value
    elif isinstance(value, dict):
        for key, part in value.items():
            if key in skip:
                continue
            yield key
            yield from strings(part)
    elif isinstance(value, list):
        for part in value:
            yield from strings(part)


def hex_number(text, label):
    if not isinstance(text, str) or not re.fullmatch(r'0x[0-9A-Fa-f]{1,8}', text):
        raise TableError('malformed hexadecimal value', label)
    return int(text, 16)


def check_header(table):
    if set(table) != HEADER_KEYS:
        raise TableError('header key set differs', ','.join(sorted(set(table) ^ HEADER_KEYS)))
    if table['schema'] != 1:
        raise TableError('schema differs')
    red = table['red_run']
    if not isinstance(red, dict) or set(red) != RED_RUN_KEYS:
        raise TableError('red_run key set differs')
    if red['exit_code'] != 1 or not isinstance(red['printed'], str) or not red['printed'].startswith('FAIL group=tracer'):
        raise TableError('red_run is not a recorded tracer failure')
    if table['claim'] != CLAIM:
        raise TableError('claim changed')
    if table['not_claimed'] != NOT_CLAIMED:
        raise TableError('not_claimed list changed')
    if table['lineages'] != LINEAGES:
        raise TableError('lineage definition changed')
    limit = table['independence_limit']
    if not isinstance(limit, str) or 'share one reverse-engineering lineage' not in limit or 'not five measurements' not in limit:
        raise TableError('independence limit changed')
    if set(table['grades']) != set(GRADES):
        raise TableError('grade table changed')
    sources = table['sources']
    if set(sources) != SOURCE_KEYS:
        raise TableError('source key set differs', ','.join(sorted(set(sources) ^ SOURCE_KEYS)))
    for key, entry in sources.items():
        if set(entry) != SOURCE_ENTRY_KEYS or not all(isinstance(value, str) and value for value in entry.values()):
            raise TableError('source entry malformed', key)
        expected = next((name for name, keys in LINEAGES['keys'].items() if key in keys), 'declared')
        if entry['lineage'] != expected:
            raise TableError('source lineage differs from the lineage definition', key)
        if not (entry['read'] == 'ledger-only' or entry['read'] == 'not applicable' or re.fullmatch(r'\d{4}-\d{2}-\d{2}', entry['read'])):
            raise TableError('source read marker malformed', key)


def check_pair(row, value):
    out_line, in_line = value['out_line'], value['in_line']
    if out_line == in_line and not row.get('control_only'):
        raise TableError('guest line pair has in equal to out', row['id'])
    word = hex_number(value.get('hex'), row['id'])
    if (word >> 16) & 0x3FF != out_line or word & 0x3FF != in_line:
        raise TableError('line pair differs from its hexadecimal word', row['id'])


def check_row(row, seen, timer_ids, sources):
    label = row.get('id', '?') if isinstance(row, dict) else '?'
    if not isinstance(row, dict):
        raise TableError('row is not an object')
    if not row.get('derived'):
        raise TableError('missing derived name', label)
    if not row.get('grade'):
        raise TableError('missing grade', label)
    extra = set(row) - ROW_KEYS - {'control_only'}
    if extra or ROW_KEYS - set(row):
        raise TableError('row field set differs', label)
    if not KEBAB.fullmatch(row['id']):
        raise TableError('row id is not kebab case', label)
    if row['derived'] != row['id']:
        raise TableError('derived name differs from the id', label)
    if row['derived'] in seen:
        raise TableError('duplicate derived name', label)
    seen.add(row['derived'])
    if row['subject'] not in SUBJECTS:
        raise TableError('unknown subject', label)
    for field in ('fact', 'note'):
        if not isinstance(row[field], str) or len(row[field]) < 8:
            raise TableError('row text field missing or too short', label + '.' + field)
    keys = row['source_keys']
    if not isinstance(keys, list) or not keys or len(set(keys)) != len(keys):
        raise TableError('source keys missing or repeated', label)
    unknown = [key for key in keys if key not in SOURCE_KEYS]
    if unknown:
        raise TableError('unknown source key', label + ' ' + ','.join(map(str, unknown)))
    locators = row['locators']
    if not isinstance(locators, list) or [item.get('key') for item in locators] != keys:
        raise TableError('locator list differs from the source keys', label)
    for item in locators:
        if set(item) != LOCATOR_KEYS or not all(isinstance(value, str) and value for value in item.values()):
            raise TableError('locator malformed', label)
        if item['revision'] != sources[item['key']]['revision']:
            raise TableError('locator revision differs from the source revision', label)
    if row['grade'] not in GRADES:
        raise TableError('unknown grade', label)
    real = set(keys) - {'declared'}
    if 'declared' not in keys and real and real <= LINEAGE_B:
        raise TableError('emulator-only row', label)
    in_a, in_b = bool(real & LINEAGE_A), bool(real & LINEAGE_B)
    if row['subject'] in ('bit3', 'bit4') and not (in_a and in_b):
        raise TableError('bit 3 or bit 4 row needs a key from each lineage', label)
    if row['grade'] == 'vendor' and 'R' not in keys:
        raise TableError('vendor row does not cite the manual', label)
    if row['grade'] == 'community-2+' and not (in_a and in_b and real & PRIMARY):
        raise TableError('community-2+ row needs two lineages and a primary key', label)
    if row['grade'] == 'community-1' and (in_a + in_b + ('R' in real)) != 1:
        raise TableError('community-1 row needs exactly one lineage', label)
    if not isinstance(row['in_slice'], bool):
        raise TableError('in_slice is not a boolean', label)
    if row['in_slice'] and row['conflict'] is not None:
        raise TableError('in-slice row has an unresolved conflict', label)
    if not row['in_slice'] and not (isinstance(row['conflict'], str) and row['conflict'] and
                                    isinstance(row['stop_test'], str) and row['stop_test']):
        raise TableError('out-of-slice row lacks a conflict and a stop test', label)
    if not isinstance(row['reuses'], list) or [name for name in row['reuses'] if name not in timer_ids]:
        raise TableError('reused id is not in the timer table', label)
    value = row['value']
    if not isinstance(value, dict) or not value:
        raise TableError('value is missing', label)
    if 'out_line' in value or 'in_line' in value:
        check_pair(row, value)
    if 'address' in value:
        address = hex_number(value['address'], label)
        if address % 4 != 0:
            raise TableError('unaligned address', label)
        if not any(low <= address <= high for low, high in WINDOWS):
            raise TableError('address outside the register windows', label)


def check_words(table):
    header = {key: part for key, part in table.items() if key != 'not_claimed'}
    for text in strings(header):
        if PHRASES.search(text):
            raise TableError('forbidden phrase outside the not_claimed list', text[:40])
        if LEAK.search(text):
            raise TableError('private identifier or path in a table string', text[:40])


def check_table(table, timer_ids):
    check_header(table)
    rows = table['literals']
    if not isinstance(rows, list):
        raise TableError('literals is not a list')
    seen = set()
    for row in rows:
        check_row(row, seen, timer_ids, table['sources'])
    missing = [name for name in REQUIRED if name not in seen]
    if missing:
        raise TableError('required row removed', ','.join(missing))
    extra = sorted(seen - set(REQUIRED))
    if extra:
        raise TableError('row not in the pinned required list', ','.join(extra))
    check_words(table)
    return len(rows)


def find(table, ident):
    return next(row for row in table['literals'] if row['id'] == ident)


def drop_keys(row, remove):
    row['source_keys'] = [key for key in row['source_keys'] if key not in remove]
    row['locators'] = [item for item in row['locators'] if item['key'] not in remove]


def planted(table):
    """Name, mutated copy, reason prefix. Every mutation must be refused for its own reason."""
    def fresh():
        return copy.deepcopy(table)

    cases = []
    t = fresh()
    find(t, 'addr-istnrm')['source_keys'].append('Z')
    cases.append(('planted-unknown-key', t, 'unknown source key'))
    t = fresh()
    del find(t, 'addr-istnrm')['grade']
    cases.append(('planted-missing-grade', t, 'missing grade'))
    t = fresh()
    del find(t, 'addr-istnrm')['derived']
    cases.append(('planted-missing-derived', t, 'missing derived name'))
    t = fresh()
    row = find(t, 'addr-istext')
    row['id'] = row['derived'] = 'addr-istnrm'
    cases.append(('planted-duplicate-derived', t, 'duplicate derived name'))
    t = fresh()
    drop_keys(find(t, 'addr-istnrm'), LINEAGE_B)
    cases.append(('planted-one-lineage-2plus', t, 'community-2+ row needs two lineages'))
    t = fresh()
    drop_keys(find(t, 'bit3-vblank-in'), LINEAGE_B)
    cases.append(('planted-bit3-one-lineage', t, 'bit 3 or bit 4 row needs a key from each lineage'))
    t = fresh()
    drop_keys(find(t, 'addr-istnrm'), LINEAGE_A)
    cases.append(('planted-emulator-only-row', t, 'emulator-only row'))
    t = fresh()
    find(t, 'conflict-bit5-naming')['in_slice'] = True
    cases.append(('planted-conflict-in-slice', t, 'in-slice row has an unresolved conflict'))
    t = fresh()
    value = find(t, 'guest-vint-pair-a')['value']
    value['in_line'] = value['out_line']
    value['hex'] = '0x00150015'
    cases.append(('planted-equal-in-out', t, 'guest line pair has in equal to out'))
    t = fresh()
    find(t, 'addr-istnrm')['value']['address'] = '0xA05F6901'
    cases.append(('planted-unaligned-address', t, 'unaligned address'))
    t = fresh()
    find(t, 'addr-istnrm')['value']['address'] = '0xA05F7000'
    cases.append(('planted-address-outside-window', t, 'address outside the register windows'))
    t = fresh()
    t['literals'] = [row for row in t['literals'] if row['id'] != 'bit3-vblank-in']
    cases.append(('planted-required-row-removed', t, 'required row removed'))
    t = fresh()
    t['claim'] = t['claim'].replace('community-grade', 'hardware-grade')
    cases.append(('planted-claim-changed', t, 'claim changed'))
    t = fresh()
    find(t, 'clock-pixel-27mhz')['note'] += ' This is hardware accurate.'
    cases.append(('planted-forbidden-phrase', t, 'forbidden phrase outside the not_claimed list'))
    return cases


def table_group():
    table = strict_json(bounded(TABLE))
    timer_ids = {entry['id'] for entry in strict_json(bounded(TIMER_TABLE))['literals']}
    rows = check_table(table, timer_ids)
    bit3, bit4 = find(table, 'bit3-vblank-in'), find(table, 'bit4-vblank-out')
    for row in (bit3, bit4):
        assert set(row['source_keys']) & LINEAGE_A and set(row['source_keys']) & LINEAGE_B, row['id']
    controls = 0
    for name, mutated, reason in planted(table):
        try:
            check_table(mutated, timer_ids)
        except TableError as error:
            assert error.reason.startswith(reason), (name, error.reason)
            print('CONTROL %s refused: %s' % (name, error.reason))
            controls += 1
            continue
        raise AssertionError('control accepted: ' + name)
    assert controls == EXPECTED_TABLE_CONTROLS, 'ran %d table controls, expected %d' % (controls, EXPECTED_TABLE_CONTROLS)
    print('GROUP table pass rows=%d controls=%d' % (rows, controls))


def load_module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def scan_model_text(text):
    """Reason string when the model text imports a repo file or uses a forbidden token; None when clean."""
    for line in text.splitlines():
        if MODEL_ANY_IMPORT.match(line) and not MODEL_ALLOWED_IMPORT.match(line):
            return 'model imports something other than json, hashlib or pathlib'
    for token in MODEL_FORBIDDEN:
        if token in text:
            return 'model text carries a forbidden token'
    return None


def model_group():
    table = strict_json(bounded(TABLE))
    model = load_module('spg_model_under_test', MODEL)
    selftest = load_module('holly_model_under_test', MODEL_TEST)
    rows = {row['id']: row['value'] for row in table['literals']}
    c = model.table_constants(table)
    assert (c.pixel_hz, c.iclk_hz) == (rows['clock-pixel-27mhz']['hz'], rows['clock-iclk-200mhz']['hz'])
    assert c.iclk_per_retired == rows['retired-is-one-iclk']['iclk_per_retired']
    assert c.wrap_extra == rows['wrap-count-plus-one']['extra'] and c.anchor_offset == rows['anchor-load-store-plus-one']['offset']
    assert (c.pixel_hz, c.iclk_hz, c.iclk_per_retired, c.wrap_extra, c.anchor_offset) == (27000000, 200000000, 1, 1, 1)
    counts = selftest.run()
    controls = counts['controls']
    # planted-table-wrap-changed: the model reads the wrap row only through the table, so a table whose wrap row says
    # no extra count must make the hand-derived self-test fail.
    planted_table = copy.deepcopy(table)
    find(planted_table, 'wrap-count-plus-one')['value']['extra'] = 0
    try:
        selftest.run(planted_table)
    except selftest.Mismatch:
        print('CONTROL planted-table-wrap-changed refused: model self-test fails when the wrap row says no extra count')
        controls += 1
    else:
        raise AssertionError('control accepted: planted-table-wrap-changed')
    text = bounded(MODEL).decode('utf-8')
    reason = scan_model_text(text)
    assert reason is None, reason
    # planted-model-import: the same scan applied to a synthetic text that imports a repository tool.
    reason = scan_model_text(text + '\nimport ' + 'test_core_bound\n')
    assert reason == 'model imports something other than json, hashlib or pathlib', reason
    print('CONTROL planted-model-import refused: %s' % reason)
    controls += 1
    assert controls == EXPECTED_MODEL_CONTROLS, 'ran %d model controls, expected %d' % (controls, EXPECTED_MODEL_CONTROLS)
    print('GROUP model pass controls=%d' % controls)


def canonical_digest(value):
    text = json.dumps(value, sort_keys=True, separators=(',', ':'), ensure_ascii=False)
    return hashlib.sha256(text.encode('utf-8')).hexdigest()


def select_rows(table):
    """Deterministic choice of the rows put to the fresh-context reviewer: (table digest, eligible count, ids)."""
    rows = table['literals']
    digest = canonical_digest(rows)
    eligible = sorted((row for row in rows if row['in_slice'] and row['grade'] != 'declared' and not row.get('control_only')
                       and set(row['source_keys']) & PRIMARY), key=lambda row: row['id'])
    count = len(eligible)
    assert count >= 3, 'fewer than three eligible rows'
    base = int(digest, 16) % count
    chosen = [eligible[(base + step) % count] for step in (0, count // 3, 2 * (count // 3))]
    ids = [row['id'] for row in chosen]
    if not any(row['subject'] in ('bit3', 'bit4', 'field') for row in chosen):
        ids.append(next(row['id'] for row in sorted(rows, key=lambda row: row['id']) if row['subject'] == 'bit3'))
    return digest, count, ids


def rows_digest(table, ids):
    return canonical_digest([row for row in table['literals'] if row['id'] in ids])


def derive_bit(table, row_id):
    row = find(table, row_id)
    names = [{'key': key, 'lineage': table['sources'][key]['lineage'],
              'mode': 'ledger-only' if table['sources'][key]['read'] == 'ledger-only' else 're-read'}
             for key in row['source_keys'] if key != 'declared']
    return {'row': row_id, 'names_it': names, 'lineage_a': [e['key'] for e in names if e['lineage'] == 'A'],
            'lineage_b': [e['key'] for e in names if e['lineage'] == 'B']}


def profile_digests(text):
    result = {}
    for name, pattern in PROFILE_PATTERNS:
        found = re.search(pattern, text, re.S)
        if found is None:
            raise TableError('profile string not found in the source', name)
        result[name] = hashlib.sha256(found.group(1).encode('utf-8')).hexdigest()
    return result


def compute_verdict(gate, table):
    """(verdict, reason) from the recorded lists only; the typed verdict is never an input."""
    for bit in ('bit3', 'bit4'):
        names = gate['bits'][bit]['names_it']
        header = [entry for entry in names if entry['key'] == 'K']
        if not header:
            return 'STOPPED', '%s has no header key' % bit
        if not any(entry['lineage'] == 'B' for entry in names):
            return 'STOPPED', '%s has no emulator key' % bit
        if any(entry['mode'] != 're-read' for entry in header):
            return 'STOPPED', 'the header key is ledger-only for %s' % bit
    if gate['conflicts_in_slice']:
        return 'STOPPED', 'an in-slice row has an unresolved conflict'
    if any(row['in_slice'] and row['conflict'] is not None for row in table['literals']):
        return 'STOPPED', 'an in-slice table row carries a conflict flag'
    if gate['corpus_admitted']:
        return 'STOPPED', 'a third-party corpus is admitted'
    derived = gate['rederivation']
    if derived is None:
        return 'PENDING', 're-derivation not done'
    if derived['independence'] != FRESH:
        return 'STOPPED', 're-derivation independence is %s, not a fresh-context subagent' % derived['independence']
    if len(derived['rows']) not in (3, 4):
        return 'STOPPED', 're-derivation covers %d rows, not three or four' % len(derived['rows'])
    if any(entry['match'] is not True for entry in derived['rows']):
        return 'STOPPED', 'a re-derived row does not match'
    return 'PASSED', ('bit 3 and bit 4 name the header key and an emulator key with the header key re-read, no in-slice '
                      'conflict, no corpus admitted, and the sampled rows re-derived by a fresh-context subagent match')


def check_gate(table, source_text):
    """Refuse a gate record that disagrees with the table or the source; return (verdict, reason)."""
    gate, baseline = table['gate'], table['baseline']
    if not isinstance(gate, dict) or set(gate) != GATE_KEYS:
        raise TableError('gate key set differs')
    if gate['claim_label'] != CLAIM_LABEL:
        raise TableError('claim label missing or changed')
    if set(gate['bits']) != set(GATE_BITS):
        raise TableError('gate bit set differs')
    for bit, row_id in GATE_BITS.items():
        if gate['bits'][bit] != derive_bit(table, row_id):
            raise TableError('gate bit entry differs from the table sources and read markers', bit)
    for entry in gate['corroboration']:
        if entry.get('lineage') != 'A' or entry.get('counted_as_second_lineage') is not False:
            raise TableError('register test program counted as a second lineage', str(entry.get('id')))
    in_slice = sorted(row['id'] for row in table['literals'] if row['in_slice'] and row['conflict'] is not None)
    if gate['conflicts_in_slice'] != in_slice:
        raise TableError('gate in-slice conflict list differs from the table')
    out_slice = [row['id'] for row in table['literals'] if row['subject'] == 'conflict']
    if gate['conflicts_out_of_slice'] != out_slice:
        raise TableError('gate out-of-slice conflict list differs from the table')
    admitted = [entry['candidate'] for entry in gate['corpus_considered'] if entry['admitted'] is not False]
    if any(entry['rights'] not in CORPUS_RIGHTS for entry in gate['corpus_considered']) or gate['corpus_admitted'] != admitted:
        raise TableError('corpus list differs from the candidates considered or lacks a rights state')
    derived = gate['rederivation']
    if derived is not None:
        selection = derived.get('selection')
        if not isinstance(selection, dict):
            raise TableError('re-derivation lacks its selection record')
        digest, count, ids = select_rows(table)
        if digest == selection['table_sha256']:
            if (selection['eligible'], selection['ids']) != (count, ids):
                raise TableError('re-derivation selection differs from the recomputed choice')
        elif rows_digest(table, selection['ids']) != selection['rows_sha256']:
            raise TableError('a re-derived row changed after the re-derivation')
        if derived['rows'] and [entry['id'] for entry in derived['rows']] != selection['ids']:
            raise TableError('re-derived rows differ from the selection')
    verdict, reason = compute_verdict(gate, table)
    if gate['verdict'] != verdict:
        raise TableError('verdict differs from its recomputation: %s, %s' % (verdict, reason))
    if gate['verdict_reason'] != reason:
        raise TableError('verdict reason differs from its recomputation: %s' % reason)
    if gate['owner_checkpoint'] != CHECKPOINT_FOR[verdict]:
        raise TableError('owner checkpoint state disagrees with the verdict: %s' % verdict)
    if baseline['profile_strings_sha256'] != profile_digests(source_text):
        raise TableError('profile string digest differs from the source')
    return verdict, reason


def fresh_rederivation(table):
    digest, count, ids = select_rows(table)
    return {
        'selection': {'table_sha256': digest, 'eligible': count, 'ids': ids, 'rows_sha256': rows_digest(table, ids)},
        'rows': [{'id': row_id, 'match': True, 'reviewer_quote_locator': 'reference'} for row_id in ids],
        'independence': FRESH}


def passing_reference(table):
    """A synthetic passing record: the real table with a matching fresh-context re-derivation. Only controls mutate it."""
    ref = copy.deepcopy(table)
    ref['gate']['rederivation'] = fresh_rederivation(ref)
    ref['gate']['verdict'], ref['gate']['verdict_reason'] = compute_verdict(ref['gate'], ref)
    ref['gate']['owner_checkpoint'] = CHECKPOINT_FOR[ref['gate']['verdict']]
    assert ref['gate']['verdict'] == 'PASSED', ref['gate']['verdict_reason']
    return ref


def resync(ref):
    """Make the gate lists and the selection follow a mutated table so only the intended defect remains."""
    for bit, ident in GATE_BITS.items():
        ref['gate']['bits'][bit] = derive_bit(ref, ident)
    ref['gate']['conflicts_in_slice'] = sorted(row['id'] for row in ref['literals'] if row['in_slice'] and row['conflict'] is not None)
    ref['gate']['rederivation'] = fresh_rederivation(ref)


def planted_gate(table):
    cases = []

    def fresh():
        return passing_reference(table)

    t = fresh()
    drop_keys(find(t, 'bit3-vblank-in'), LINEAGE_B)
    resync(t)
    cases.append(('planted-gate-bit3-one-lineage', t, 'verdict differs from its recomputation: STOPPED, bit3 has no emulator key'))
    t = fresh()
    t['sources']['K']['read'] = 'ledger-only'
    resync(t)
    cases.append(('planted-gate-ledger-only-key', t, 'verdict differs from its recomputation: STOPPED, the header key is ledger-only'))
    t = fresh()
    find(t, 'conflict-bit5-naming')['in_slice'] = True
    resync(t)
    cases.append(('planted-gate-conflict-in-slice', t, 'verdict differs from its recomputation: STOPPED, an in-slice row has an unresolved conflict'))
    t = fresh()
    t['gate']['rederivation']['rows'][0]['match'] = False
    cases.append(('planted-gate-verdict-typed-passed-on-failure', t, 'verdict differs from its recomputation: STOPPED, a re-derived row does not match'))
    t = fresh()
    t['gate']['corpus_considered'][0]['admitted'] = True
    t['gate']['corpus_admitted'] = [t['gate']['corpus_considered'][0]['candidate']]
    cases.append(('planted-gate-corpus-admitted', t, 'verdict differs from its recomputation: STOPPED, a third-party corpus is admitted'))
    t = fresh()
    t['baseline']['profile_strings_sha256']['scene'] = '0' * 64
    cases.append(('planted-gate-baseline-changed', t, 'profile string digest differs from the source'))
    t = fresh()
    t['gate']['corroboration'][0]['counted_as_second_lineage'] = True
    cases.append(('planted-gate-lineage-a-tatest-counted-twice', t, 'register test program counted as a second lineage'))
    t = fresh()
    del t['gate']['claim_label']
    cases.append(('planted-gate-claim-label-missing', t, 'gate key set differs'))
    t = fresh()
    t['gate']['rederivation']['independence'] = 'same-context'
    cases.append(('planted-gate-rederivation-same-context', t, 'verdict differs from its recomputation: STOPPED, re-derivation independence is same-context'))
    return cases


def gate_group():
    table = strict_json(bounded(TABLE))
    source_text = bounded(SOURCE_FILE).decode('utf-8')
    verdict, reason = check_gate(table, source_text)
    check_gate(passing_reference(table), source_text)
    controls = 0
    for name, mutated, expected in planted_gate(table):
        try:
            check_gate(mutated, source_text)
        except TableError as error:
            assert error.reason.startswith(expected), (name, error.reason)
            print('CONTROL %s refused: %s' % (name, error.reason))
            controls += 1
            continue
        raise AssertionError('control accepted: ' + name)
    assert controls == EXPECTED_GATE_CONTROLS, 'ran %d gate controls, expected %d' % (controls, EXPECTED_GATE_CONTROLS)
    print('GATE verdict=%s checkpoint=%s: %s' % (verdict, table['gate']['owner_checkpoint'], reason))
    print('GROUP gate pass controls=%d' % controls)


def timer_helpers():
    """The timer record's word parser, table extractor and digest function, loaded rather than copied."""
    return load_module('timer_metadata_helpers', TIMER_METADATA)


def suite_text():
    return bounded(C_SUITE).decode('utf-8')


def literal_value(token):
    return int(token, 16)


def check_tag(label, values, comment, entries, prefixes):
    """One expected row: a table row name whose value contains a constant of the row, or a derived tag with its arithmetic."""
    if comment is None or not comment.strip():
        raise TableError('suite row has neither a table row name nor a derived tag', label)
    ids, _, note = comment.partition('derived:')
    names = KEBAB_TOKEN.findall(ids)
    for name in names:
        if name not in entries:
            raise TableError('suite row name is not in the table', '%s %s' % (label, name))
        hexes = hex_numbers(entries[name]['value'])
        if hexes and not any(value in hexes for value in values):
            raise TableError('suite value differs from its table row', '%s %s' % (label, name))
    if note:
        if len(note.strip()) < 12:
            raise TableError('suite derived tag has no derivation', label)
        for name in KEBAB_TOKEN.findall(note):
            if name.split('-')[0] in prefixes and name not in entries:
                raise TableError('suite derived name is not in the table', '%s %s' % (label, name))
    elif not names:
        raise TableError('suite row has neither a table row name nor a derived tag', label)
    return 'linked' if names else 'derived'


def hex_numbers(value):
    if isinstance(value, str):
        return [int(value, 16)] if re.fullmatch(r'0x[0-9A-Fa-f]+', value) else []
    if isinstance(value, dict):
        return [item for part in value.values() for item in hex_numbers(part)]
    if isinstance(value, list):
        return [item for part in value for item in hex_numbers(part)]
    return []


def row_values(text):
    values = [literal_value(token) for token in HEX_LITERAL.findall(text)]
    values += [int(token) for token in DEC_LITERAL.findall(text)]
    return values


def check_rows(text, table):
    """Total gate over every SUITE_ constant with a sized literal and every *_rows table of the C suite."""
    entries = {row['id']: row for row in table['literals']}
    prefixes = {name.split('-')[0] for name in entries}
    stats = {'linked': 0, 'derived': 0, 'rows': 0}
    for match in DEFINE_ROW.finditer(text):
        label, value, comment = match.groups()
        if not re.search(r'UINT(?:32|64)_C\(', value):
            continue
        stats[check_tag(label, row_values(value), comment, entries, prefixes)] += 1
        stats['rows'] += 1
    tables = TABLE_HEAD.findall(text)
    assert len(tables) >= 4, 'expected-row table inventory is too small'
    for match in TABLE_HEAD.finditer(text):
        end = text.index('\n};', match.end())
        body = text[match.end():end]
        lines = [line for line in body.splitlines() if line.strip()]
        assert lines, 'empty row table ' + match.group(1)
        for line in lines:
            if not line.strip().startswith('{'):
                raise TableError('suite row is not on one line', match.group(1))
            found = re.match(r'\s*\{(.*)\},?\s*(?:/\*\s*(.*?)\s*\*/)?\s*$', line)
            if found is None:
                raise TableError('suite row does not parse', match.group(1))
            stats[check_tag('%s row' % match.group(1), row_values(found.group(1)), found.group(2), entries, prefixes)] += 1
            stats['rows'] += 1
    return stats


def table_offset(rows, hcount, vcount, line, frame):
    """Event offset recomputed from the table rows only, with its own ceiling division."""
    extra = rows['wrap-count-plus-one']['extra']
    pixels = frame * (hcount + extra) * (vcount + extra) + line * (hcount + extra)
    numerator = pixels * rows['clock-iclk-200mhz']['hz']
    denominator = rows['clock-pixel-27mhz']['hz'] * rows['retired-is-one-iclk']['iclk_per_retired']
    return -((-numerator) // denominator)


def suite_define(text, name):
    found = re.search(r'^#define %s +UINT(?:32|64)_C\(([0-9A-Fa-fx]+)\)' % name, text, re.M)
    if found is None:
        raise TableError('suite constant not found', name)
    return int(found.group(1), 0)


def check_events(text, table, offset_fn):
    """Three-way agreement of every event constant: the C constant, the value from the table rows, the model."""
    model = load_module('spg_model_for_suite', MODEL)
    c = model.table_constants(table)
    rows = {row['id']: row['value'] for row in table['literals']}
    hcount, vcount = model.split_load(int(rows['guest-load-vga']['hex'], 16))
    pairs = {'A': int(rows['guest-vint-pair-a']['hex'], 16), 'B': int(rows['guest-vint-pair-b']['hex'], 16),
             'C': suite_define(text, 'SUITE_PAIR_C')}
    for name, (pair, kind, frame) in EVENT_CONSTANTS.items():
        in_line, out_line = model.split_vint(pairs[pair])
        line = in_line if kind == 'in' else out_line
        from_table = table_offset(rows, hcount, vcount, line, frame)
        from_model = offset_fn(c, hcount, vcount, line, frame)
        value = suite_define(text, name)
        if value != from_table:
            raise TableError('suite event constant differs from the table-derived value', name)
        if value != from_model:
            raise TableError('suite event constant differs from the model offset', name)
    out_a = suite_define(text, 'SUITE_OFFSET_OUT_A')
    if suite_define(text, 'SUITE_DISTANCE_A') != suite_define(text, 'SUITE_OFFSET_IN_A') - out_a:
        raise TableError('suite distance A differs from its event constants')
    if suite_define(text, 'SUITE_DISTANCE_B') != suite_define(text, 'SUITE_OFFSET_IN_B') - out_a:
        raise TableError('suite distance B differs from its event constants')
    lines = {name: rows[name] for name in ('distance-out21-in260-239-lines', 'distance-out21-in520-499-lines')}
    assert lines['distance-out21-in260-239-lines']['lines'] == 260 - 21 and lines['distance-out21-in520-499-lines']['lines'] == 520 - 21


def check_pairs(text):
    """No guest pair carries the in line equal to the out line."""
    found = [int(token, 16) for token in re.findall(r'bits_pair\(UINT32_C\((0x[0-9A-Fa-f]{8})\)', text)]
    found += [int(token, 16) for token in re.findall(r'^#define SUITE_PAIR_\w+ +UINT32_C\((0x[0-9A-Fa-f]{8})\)', text, re.M)]
    for match in TABLE_HEAD.finditer(text):
        if match.group(1) == 'neg_rows':
            body = text[match.end():text.index('\n};', match.end())]
            found += [int(token, 16) for token in re.findall(r'\{"[a-z0-9-]+", UINT32_C\((0x[0-9A-Fa-f]{8})\)', body)]
    assert len(found) >= 7, 'guest pair inventory is too small'
    for value in found:
        if (value & 0x3FF) == ((value >> 16) & 0x3FF):
            raise TableError('guest line pair has in equal to out', '0x%08X' % value)
    return len(found)


def suite_checks(text, table, offset_fn):
    stats = check_rows(text, table)
    check_events(text, table, offset_fn)
    stats['pairs'] = check_pairs(text)
    return stats


def planted_suite(text):
    cases = []
    cases.append(('planted-suite-constant-changed', text.replace('SUITE_ISTNRM UINT32_C(0xA05F6900)', 'SUITE_ISTNRM UINT32_C(0xA05F6904)'),
                  'suite value differs from its table row'))
    cases.append(('planted-suite-untagged-row', text.replace('/* derived: call 1 ends at 1,000,000, 652,462 before the first event at 1,652,462 */', ''),
                  'suite row has neither a table row name nor a derived tag'))
    cases.append(('planted-suite-unknown-row-name', text.replace('/* addr-istnrm */', '/* addr-istnrx */'), 'suite row name is not in the table'))
    cases.append(('planted-suite-pair-equal', text.replace('bits_pair(UINT32_C(0x00150104)', 'bits_pair(UINT32_C(0x01040104)', 1),
                  'guest line pair has in equal to out'))
    for name, mutated, _ in cases:
        assert mutated != text, 'planted text unchanged: ' + name
    return cases


def suite_group():
    table = strict_json(bounded(TABLE))
    text = suite_text()
    model = load_module('spg_model_for_planted', MODEL)
    stats = suite_checks(text, table, model.event_offset)
    controls = 0
    for name, mutated, expected in planted_suite(text):
        try:
            suite_checks(mutated, table, model.event_offset)
        except TableError as error:
            assert error.reason.startswith(expected), (name, error.reason)
            print('CONTROL %s refused: %s' % (name, error.reason))
            controls += 1
            continue
        raise AssertionError('control accepted: ' + name)
    # planted-model-offset-differs: the model returns an offset one retired instruction late.
    try:
        suite_checks(text, table, lambda *args: model.event_offset(*args) + 1)
    except TableError as error:
        assert error.reason == 'suite event constant differs from the model offset', error.reason
        print('CONTROL planted-model-offset-differs refused: %s' % error.reason)
        controls += 1
    else:
        raise AssertionError('control accepted: planted-model-offset-differs')
    assert controls == EXPECTED_SUITE_CONTROLS, 'ran %d suite controls, expected %d' % (controls, EXPECTED_SUITE_CONTROLS)
    print('SUITE rows=%d linked=%d derived=%d pairs=%d' % (stats['rows'], stats['linked'], stats['derived'], stats['pairs']))
    print('GROUP suite pass controls=%d' % controls)


def decode_rows():
    timer = strict_json(bounded(TIMER_RECORD))
    core = {row['name']: (int(row['mask'], 16), int(row['match'], 16)) for row in timer['decode_table']['core_subset']}
    system = strict_json(bounded(SYSTEM_TABLE))
    rows = {entry['id']: (int(entry['mask'], 16), int(entry['match'], 16)) for entry in system['literals'] if 'mask' in entry}
    return core, rows


def check_record(record, table, suite):
    if isinstance(record, dict) and 'local_encoding_crosscheck' not in record:
        raise TableError('record lacks the local-tier crosscheck entry')
    if not isinstance(record, dict) or set(record) != RECORD_KEYS:
        raise TableError('record key inventory differs')
    if record['schema'] != 1 or record['fixture_id'] != 'dreamblast-holly-v1' or record['profile'] != 'dreamcast-direct-load-video':
        raise TableError('record identity differs')
    if record['independence_limit'] != table['independence_limit']:
        raise TableError('record independence limit differs from the table header')
    if record['rights_status'] != RIGHTS:
        raise TableError('record rights changed')
    if record['tiers'] != {'portable': ['holly_provenance', 'holly_state', 'holly_state_probe', 'holly_mutation_lane'], 'local_toolchain': ['holly_encoding_crosscheck', 'video_guest_admission', 'video_guest_contract']}:
        raise TableError('record tiers differ')
    ids = {row['id'] for row in table['literals']}
    for item in record['declared_simplifications']:
        if item['row'] not in ids:
            raise TableError('declared simplification names no table row', item['id'])
    if [item['id'] for item in record['declared_simplifications']] != SIMPLIFICATION_IDS:
        raise TableError('declared simplification inventory differs')
    for item in record['declared_simplifications']:
        if item['id'] == 'reset-clears-holly-state' and (set(item) != {'id', 'row', 'phrase', 'case'} or
                                                          not isinstance(item['case'], str) or '"%s"' % item['case'] not in suite):
            raise TableError('declared simplification names no suite case', item['id'])
    crosscheck = record.get('local_encoding_crosscheck')
    if not isinstance(crosscheck, dict) or crosscheck.get('status') != 'present' or crosscheck.get('suite') != 'holly_encoding_crosscheck' or \
            'assembler' not in crosscheck.get('reason', ''):
        raise TableError('record lacks the local-tier crosscheck entry')
    controls = record['controls']
    if not isinstance(controls, dict) or set(controls) != {'provenance_planted', 'state'} or controls['provenance_planted'] != PLANTED_NAMES:
        raise TableError('record control inventory differs')
    if record['video_profile_tokens'] != list(VIDEO_TOKENS):
        raise TableError('record token list differs')


def check_arrays(text, record):
    helpers = timer_helpers()
    aliases = record['decode_table']['aliases']
    names = sorted(set(re.findall(r'static const uint16_t (suite_\w+_words)\[\]', text)))
    if names != sorted(row['name'] for row in record['word_arrays']):
        raise TableError('word array inventory differs from the record')
    core, system = decode_rows()
    used_core, used_system = set(), set()
    for row in record['word_arrays']:
        if set(row) != {'name', 'words', 'data_words', 'sha256'}:
            raise TableError('word array row keys differ', row['name'])
        try:
            body = helpers.table_body(text, row['name'])
            words = helpers.parse_words(body, row['name'])
        except AssertionError as error:
            raise TableError('word array does not parse: %s' % error, row['name'])
        if re.sub(r'UINT16_C\(0x[0-9A-Fa-f]{4}\)|[,\s]', '', helpers.strip_comments(body)) != '':
            raise TableError('word array carries something other than typed halfwords', row['name'])
        if row['words'] != len(words) or row['data_words'] != sum(1 for _, ident in words if ident.startswith('data:')):
            raise TableError('word array counts differ from the record', row['name'])
        if row['sha256'] != helpers.words_digest(words):
            raise TableError('word array digest differs from the record', row['name'])
        for word, ident in words:
            if ident.startswith('data:'):
                continue
            target = aliases.get(ident, ident)
            mask, match = core.get(target) or system.get(target) or (None, None)
            (used_core if ident.startswith('core:') else used_system).add(ident)
            if mask is None:
                raise TableError('instruction word has no decode row', '%s %s' % (row['name'], ident))
            if (word & mask) != match:
                raise TableError('instruction word differs from its decode row', '%04X %s' % (word, ident))
    if record['decode_table']['used'] != {'core': sorted(used_core), 'system': sorted(used_system)}:
        raise TableError('record decode inventory differs from the words')
    return len(names)


def check_controls(text, record):
    """The record's state control inventory equals the names and reasons the suite source declares, in order."""
    names = re.search(r'control_names\[[^\]]*\]\s*=\s*\{(.*?)\};', text, re.S)
    reasons = re.search(r'control_reasons\[[^\]]*\]\s*=\s*\{(.*?)\};', text, re.S)
    if names is None or reasons is None:
        raise TableError('suite source declares no control inventory')
    parsed_names = re.findall(r'"([^"]*)"', names.group(1))
    parsed_reasons = re.findall(r'"([^"]*)"', reasons.group(1))
    declared = record['controls']['state']
    if not isinstance(declared, list) or any(not isinstance(row, dict) or set(row) != {'name', 'reason_prefix'} for row in declared):
        raise TableError('control inventory differs from the suite source', 'record rows')
    if [row['name'] for row in declared] != parsed_names or len(parsed_reasons) != len(parsed_names):
        raise TableError('control inventory differs from the suite source', 'names')
    for row, reason in zip(declared, parsed_reasons):
        if not row['reason_prefix'] or not reason.startswith(row['reason_prefix']):
            raise TableError('control inventory differs from the suite source', 'reason ' + row['name'])
    if len(set(parsed_names)) != len(parsed_names) or len(set(parsed_reasons)) != len(parsed_reasons):
        raise TableError('control inventory differs from the suite source', 'duplicate')
    return len(parsed_names)


def check_tokens(source_text):
    found = re.search(VIDEO_PATTERN, source_text)
    scene = re.search(SCENE_PATTERN, source_text, re.S)
    if found is None or scene is None:
        raise TableError('profile string not found in the source')
    tokens = found.group(1).split(',')
    for token in VIDEO_TOKENS:
        if token not in tokens:
            raise TableError('video profile string lacks a declared token', token)
    scene_tokens = scene.group(1).split(',')
    for token in SCENE_ONLY_TOKENS:
        assert token in scene_tokens, 'scene string lost ' + token
        if token in tokens:
            raise TableError('video profile string carries a scene-only token', token)
    return len(tokens)


def planted_words(text, record, source_text):
    cases = []
    changed = text.replace('UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */', 'UINT16_C(0x482F), /* ldc-vbr | ldc r8,vbr */', 1)
    cases.append(('planted-words-digest-changed', changed, record, source_text, 'word array digest differs from the record'))
    stripped = text.replace('/* core:mov-l-pcrel | mov.l .+44,r8 */', '/* | mov.l .+44,r8 */', 1)
    cases.append(('planted-words-core-tag-removed', stripped, record, source_text, 'word array does not parse'))
    lacking = source_text.replace(',HBlank,', ',', 1)
    cases.append(('planted-token-removed', text, record, lacking, 'video profile string lacks a declared token'))
    without = copy.deepcopy(record)
    del without['local_encoding_crosscheck']
    cases.append(('planted-crosscheck-deferral-removed', text, without, source_text, 'record lacks the local-tier crosscheck entry'))
    short = copy.deepcopy(record)
    short['controls']['state'].pop()
    cases.append(('planted-controls-inventory-short', text, short, source_text, 'control inventory differs from the suite source'))
    kept = copy.deepcopy(record)
    kept['declared_simplifications'].pop()
    cases.append(('planted-simplification-removed', text, kept, source_text, 'declared simplification inventory differs'))
    for name, mutated, rec, src, _ in cases:
        assert (mutated, rec, src) != (text, record, source_text), 'planted input unchanged: ' + name
    return cases


def words_checks(text, record, table, source_text):
    check_record(record, table, text)
    count = check_arrays(text, record)
    check_controls(text, record)
    tokens = check_tokens(source_text)
    return count, tokens


def words_group():
    table = strict_json(bounded(TABLE))
    record = strict_json(bounded(RECORD))
    text = suite_text()
    source_text = bounded(SOURCE_FILE).decode('utf-8')
    count, tokens = words_checks(text, record, table, source_text)
    if table['baseline']['profile_strings_sha256'] != profile_digests(source_text):
        raise TableError('profile string digest differs from the source')
    controls = 0
    for name, mutated, rec, src, expected in planted_words(text, record, source_text):
        try:
            words_checks(mutated, rec, table, src)
        except (TableError, AssertionError) as error:
            reason = error.reason if isinstance(error, TableError) else str(error)
            assert reason.startswith(expected), (name, reason)
            print('CONTROL %s refused: %s' % (name, reason))
            controls += 1
            continue
        raise AssertionError('control accepted: ' + name)
    assert controls == EXPECTED_WORDS_CONTROLS, 'ran %d words controls, expected %d' % (controls, EXPECTED_WORDS_CONTROLS)
    print('WORDS arrays=%d video_tokens=%d' % (count, tokens))
    print('GROUP words pass controls=%d' % controls)


STOPS = ROOT / 'tests/fixtures/sh4/holly_stops.json'
HOLLY_SOURCE = ROOT / 'src/db_holly.c'
PUBLIC_HEADER = ROOT / 'include/dreamblast/dreamblast.h'
EXPECTED_STOPS_CONTROLS = 7
STOP_TOP_KEYS = {'schema', 'note', 'rows'}
STOP_ROW_KEYS = {'id', 'profile', 'steps', 'precondition', 'observed_stop', 'stop_step', 'source', 'status', 'group', 'literal', 'note'}
STEP_KEYS = {'access', 'width', 'address', 'value'}
STOP_CODES = ('DB_STOP_UNSUPPORTED_OPCODE', 'DB_STOP_STORE_FAULT', 'DB_STOP_LOAD_FAULT', 'accepted-ignored', 'accepted')
FAULT_CODES = STOP_CODES[:3]
ACCEPT_CODES = STOP_CODES[3:]
STOP_STATUS = ('refusing-now', 'accepted-now', 'new-core-work')
STOP_PROFILES = ('video', 'scene', 'program', 'diagnostic')
OLDER_PROFILES = ('scene', 'program', 'diagnostic')
STOP_SOURCE_FILES = ('src/db_holly.c', 'src/dreamblast.c', 'src/db_cpu.c')
UNALIGNED_ROWS = ('istnrm-unaligned-store', 'istnrm-unaligned-load', 'spg-vint-unaligned-load')
PAL_ROW = 'pal-vint-line-623'
STOP_REQUIRED = (
    'iml6-bit5', 'iml2-bit0', 'iml4-bit31', 'status-write', 'different-load-running', 'different-vint-running', 'stray-load-bits',
    'stray-vint-bits', 'line-above-vcount', 'pal-vint-line-623', 'hblank-int-store', 'hblank-int-load', 'iml2-ext-store',
    'iml2-err-store', 'iml4-ext-store', 'iml4-err-store', 'iml6-ext-store', 'iml6-err-store', 'istnrm-word-store',
    'istnrm-byte-load', 'istnrm-unaligned-store', 'sof2-store', 'border-store', 'spg-control-store', 'vram-alias-store',
    'istext-write', 'isterr-write', 'istnrm-other-bits', 'load-859-columns-accepted', 'pal-load-vcount-624',
    'load-clock-bit-clear', 'clock-bit-cleared-running', 'clock-bit-kept-running', 'clock-word-rewritten-running', 'scene-istnrm-store', 'scene-status-load', 'program-istnrm-store',
    'program-status-load', 'diagnostic-istnrm-store', 'diagnostic-status-load', 'iml2-bit5', 'iml4-bit5', 'istnrm-unaligned-load',
    'spg-status-byte-store', 'spg-load-half-load', 'iml6-half-store', 'spg-vint-unaligned-load', 'spg-control-load', 'load-vcount-523',
    'load-clock-never-written', 'load-line-equal-vcount-accepted')


def holly_words(source_text):
    """The nine video-profile Holly register words, the first nine of the fifteen the Core lists."""
    found = re.search(r'holly_words\[15\]\s*=\s*\{(.*?)\};', source_text, re.S)
    if found is None:
        raise TableError('Holly word list not found in the source')
    words = [int(token, 16) for token in re.findall(r'UINT32_C\((0x[0-9A-Fa-f]+)\)', found.group(1))]
    if len(words) != 15:
        raise TableError('Holly word list does not hold fifteen words')
    return words[:9]


def pvr_words(header_text):
    base = re.search(r'#define DB_PVR_BASE UINT32_C\((0x[0-9A-Fa-f]+)\)', header_text)
    offsets = re.findall(r'#define DB_PVR_FB_\w+ \(DB_PVR_BASE \+ UINT32_C\((0x[0-9A-Fa-f]+)\)\)', header_text)
    if base is None or len(offsets) != 4:
        raise TableError('PVR word list not found in the public header')
    return [int(base.group(1), 16) + int(offset, 16) for offset in offsets]


def check_step(step, label, unaligned):
    if not isinstance(step, dict) or set(step) != STEP_KEYS:
        raise TableError('step field set differs', label)
    if step['access'] not in ('store', 'load') or step['width'] not in (1, 2, 4) or type(step['width']) is not int:
        raise TableError('step access or width is not allowed', label)
    address = hex_number(step['address'], label)
    if (step['access'] == 'store') != (step['value'] is not None):
        raise TableError('a store carries a value and a load carries none', label)
    if step['value'] is not None:
        hex_number(step['value'], label)
    if (address % step['width'] == 0) == unaligned:
        raise TableError('step alignment differs from the row kind', label)
    return address


def check_stops(table, literal_ids, sources, words, pvr):
    if not isinstance(table, dict) or set(table) != STOP_TOP_KEYS or table['schema'] != 1 or not isinstance(table['note'], str):
        raise TableError('stop table header differs')
    rows = table['rows']
    if not isinstance(rows, list):
        raise TableError('stop rows are not a list')
    seen = set()
    for row in rows:
        label = row.get('id', '?') if isinstance(row, dict) else '?'
        if not isinstance(row, dict) or set(row) != STOP_ROW_KEYS:
            raise TableError('stop row field set differs', label)
        if not KEBAB.fullmatch(row['id']):
            raise TableError('stop row id is not kebab case', label)
        if row['id'] in seen:
            raise TableError('duplicate stop row id', label)
        seen.add(row['id'])
        if row['profile'] not in STOP_PROFILES or row['status'] not in STOP_STATUS:
            raise TableError('unknown profile or status', label)
        if row['group'] != ('stops' if row['profile'] == 'video' else 'profiles'):
            raise TableError('group differs from the profile', label)
        for field in ('precondition', 'note'):
            if not isinstance(row[field], str) or len(row[field]) < 8:
                raise TableError('row text field missing or too short', label + '.' + field)
        steps = row['steps']
        if not isinstance(steps, list) or not steps:
            raise TableError('steps missing', label)
        unaligned = row['id'] in UNALIGNED_ROWS
        addresses = [check_step(step, label, unaligned and index == len(steps) - 1) for index, step in enumerate(steps)]
        if row['observed_stop'] not in STOP_CODES:
            raise TableError('unknown observed stop code', label)
        source = row['source']
        if not isinstance(source, dict) or set(source) != {'function', 'file'} or source['file'] not in STOP_SOURCE_FILES:
            raise TableError('source is not a function and a Core file', label)
        if re.search(r'(?<![A-Za-z0-9_])' + re.escape(str(source['function'])) + r'\s*\(', sources[source['file']]) is None:
            raise TableError('source function not found in its file', label + ' ' + str(source['function']))
        if row['literal'] is not None and row['literal'] not in literal_ids:
            raise TableError('literal is not a row of the literal table', label)
        stop_step, status, observed = row['stop_step'], row['status'], row['observed_stop']
        judged = len(steps) - 1 if stop_step is None else stop_step
        if status == 'accepted-now':
            if stop_step is not None or observed not in ACCEPT_CODES:
                raise TableError('accepted row carries a stop', label)
        else:
            if type(stop_step) is not int or not 0 <= stop_step < len(steps) or observed not in FAULT_CODES:
                raise TableError('refusing row has no stop step or no stop code', label)
        step = steps[judged]
        video = row['profile'] == 'video'
        resolves = video and step['width'] == 4 and addresses[judged] % 4 == 0 and addresses[judged] in words + pvr
        if status == 'accepted-now' and not resolves:
            raise TableError('accepted row addresses a word that does not resolve', label)
        if status == 'refusing-now':
            expected = ('DB_STOP_UNSUPPORTED_OPCODE' if step['access'] == 'store' else None) if resolves else \
                'DB_STOP_STORE_FAULT' if step['access'] == 'store' else 'DB_STOP_LOAD_FAULT'
            if expected is None:
                raise TableError('a load of a modelled word is never refused', label)
            if observed != expected:
                raise TableError('stop code differs from the stop the source rules give', '%s %s %s' % (label, observed, expected))
        if status == 'new-core-work' and (observed != 'DB_STOP_UNSUPPORTED_OPCODE' or step['access'] != 'store' or not video or
                                          step['width'] != 4 or addresses[judged] not in words + pvr):
            raise TableError('new-core-work row is not a value refusal of a modelled word', label)
        if row['id'] == PAL_ROW:
            if stop_step != 1 or steps[0]['access'] != 'store' or addresses[0] != words[6] or steps[1]['access'] != 'store' \
                    or addresses[1] != words[7]:
                raise TableError('PAL row does not stop at the SPG_LOAD store after an accepted VBLANK_INT store', label)
    missing = [name for name in STOP_REQUIRED if name not in seen]
    if missing:
        raise TableError('required stop row removed', ','.join(missing))
    extra = sorted(seen - set(STOP_REQUIRED))
    if extra:
        raise TableError('stop row not in the pinned required list', ','.join(extra))
    older = [row for row in rows if row['group'] == 'profiles']
    for profile in OLDER_PROFILES:
        accesses = {row['steps'][-1]['access'] for row in older if row['profile'] == profile}
        if accesses != {'store', 'load'}:
            raise TableError('profile rows do not cover a store and a load', profile)
    for text in strings(table):
        if PHRASES.search(text) or LEAK.search(text):
            raise TableError('private identifier, path or forbidden phrase in a stop table string', text[:40])
    return len(rows)


def stop_row(table, ident):
    return next(row for row in table['rows'] if row['id'] == ident)


def planted_stops(table):
    cases = []
    t = copy.deepcopy(table)
    stop_row(t, 'iml6-bit5')['observed_stop'] = 'DB_STOP_STORE_FAULT'
    cases.append(('planted-stops-wrong-code', t, 'stop code differs from the stop the source rules give'))
    t = copy.deepcopy(table)
    stop_row(t, 'iml6-bit5')['status'] = 'refused-later'
    cases.append(('planted-stops-unknown-status', t, 'unknown profile or status'))
    t = copy.deepcopy(table)
    stop_row(t, 'iml2-bit0')['id'] = 'iml6-bit5'
    cases.append(('planted-stops-duplicate-id', t, 'duplicate stop row id'))
    t = copy.deepcopy(table)
    stop_row(t, 'iml6-bit5')['source']['function'] = 'holly_writ'
    cases.append(('planted-stops-absent-function', t, 'source function not found in its file'))
    t = copy.deepcopy(table)
    stop_row(t, 'iml6-bit5')['literal'] = 'no-such-literal-row'
    cases.append(('planted-stops-absent-literal', t, 'literal is not a row of the literal table'))
    return cases


STOP_C_ROW = re.compile(r'^\s*\{"([a-z0-9-]+)", (\w+), (STOP_\w+), (DB_STOP_\w+), (-?\d+), (?:FX_NONE|FX\(0x[0-9A-Fa-f]+\)), \{(.*)\}\},?\s*(?:/\*.*\*/)?\s*$')
STOP_C_STEP = re.compile(r'(ST|LD)\((0x[0-9A-Fa-f]+), (\d)(?:, (0x[0-9A-Fa-f]+))?\)')
STOP_C_PROFILES = {'SUITE_VIDEO_PROFILE': 'video', 'SUITE_SCENE_PROFILE': 'scene', 'SUITE_PROGRAM_PROFILE': 'program',
                   'SUITE_DIAGNOSTIC_PROFILE': 'diagnostic'}
STOP_C_MODES = {'never written': 'STOP_UNCLOCKED', 'bits 3 and 4 latched': 'STOP_LATCHED'}


def suite_stop_rows(text, table_name):
    """The rows of one stop table of the C suite as (id, profile, mode, stop, stop step, steps), in source order."""
    result = []
    for line in row_body(text, table_name).splitlines():
        if not line.strip():
            continue
        found = STOP_C_ROW.match(line)
        if found is None:
            raise TableError('stop table row of the suite does not parse', table_name)
        ident, profile, mode, stop, stop_step, steps = found.groups()
        if profile not in STOP_C_PROFILES:
            raise TableError('stop table row of the suite names an unknown profile', ident)
        parsed = []
        for kind, address, width, value in STOP_C_STEP.findall(steps):
            parsed.append(('load' if kind == 'LD' else 'store', int(width), int(address, 16), int(value, 16) if value else None))
        if re.sub(r'\s|,', '', STOP_C_STEP.sub('', steps)) != '':
            raise TableError('stop table row of the suite carries something other than steps', ident)
        result.append((ident, STOP_C_PROFILES[profile], mode, stop, int(stop_step), parsed))
    return result


def check_stop_suite(table, text):
    """The C row tables hold the rows of the stop table: ids in order, profiles, steps, stops and stop steps."""
    for name, group in (('stops_rows', 'stops'), ('profiles_rows', 'profiles')):
        expected = []
        for row in table['rows']:
            if row['group'] != group:
                continue
            mode = 'STOP_CLOCKED'
            for phrase, token in STOP_C_MODES.items():
                if phrase in row['precondition']:
                    mode = token
            if row['profile'] != 'video':
                mode = 'STOP_UNCLOCKED'
            accepted = row['status'] == 'accepted-now'
            steps = [(step['access'], step['width'], int(step['address'], 16), None if step['value'] is None else int(step['value'], 16))
                     for step in row['steps']]
            expected.append((row['id'], row['profile'], mode, 'DB_STOP_BUDGET' if accepted else row['observed_stop'],
                             -1 if accepted else row['stop_step'], steps))
        found = suite_stop_rows(text, name)
        if [row[0] for row in found] != [row[0] for row in expected]:
            raise TableError('stop rows of the suite differ from the stop table: ids', name)
        for mine, theirs in zip(found, expected):
            if mine != theirs:
                raise TableError('stop rows of the suite differ from the stop table: row', mine[0])
    return len(suite_stop_rows(text, 'stops_rows')) + len(suite_stop_rows(text, 'profiles_rows'))


PROBE_C_ROW = re.compile(r'^\s*\{"([a-z0-9-]+)", (PROBE_\w+), (DB_STOP_\w+), (-?\d+), (\d)U, \{(.*)\}\},?\s*$')
PROBE_C_STEP = re.compile(r'\{([01])U, (\d), UINT32_C\((0x[0-9A-Fa-f]+)\), (?:UINT32_C\((0x[0-9A-Fa-f]+)\)|0U)\}')
PROBE_STOPS = ('DB_STOP_UNSUPPORTED_OPCODE', 'DB_STOP_STORE_FAULT', 'DB_STOP_LOAD_FAULT')


def probe_text():
    return bounded(C_PROBE).decode('utf-8')


def check_probe_rows(table, text):
    """The rows of the probe are the video profile refusal rows of the stop table, in order, with the same steps, stop and stop step."""
    expected = []
    for row in table['rows']:
        if row['profile'] != 'video' or row['observed_stop'] not in PROBE_STOPS:
            continue
        steps = [(step['access'], step['width'], int(step['address'], 16), int(step['value'], 16) if step['value'] else None)
                 for step in row['steps']]
        expected.append((row['id'], 'PROBE_UNCLOCKED' if row['precondition'] == 'FB_R_CTRL never written' else 'PROBE_CLOCKED',
                         row['observed_stop'], row['stop_step'], steps))
    found = re.search(r'static const probe_row probe_rows\[\] = \{\n(.*?)\n\};', text, re.S)
    if found is None:
        raise TableError('probe row table not found')
    parsed = []
    for line in found.group(1).splitlines():
        match = PROBE_C_ROW.match(line)
        if match is None:
            raise TableError('probe row does not parse', line[:40])
        ident, mode, stop, stop_step, count, steps = match.groups()
        items = [('load' if load == '1' else 'store', int(width), int(address, 16), int(value, 16) if value else None)
                 for load, width, address, value in PROBE_C_STEP.findall(steps)]
        if len(items) != int(count):
            raise TableError('probe row step count differs', ident)
        parsed.append((ident, mode, stop, int(stop_step), items))
    if parsed != expected:
        raise TableError('probe rows differ from the stop table', 'rows %d, expected %d' % (len(parsed), len(expected)))
    return len(parsed)


def stops_group():
    table = strict_json(bounded(STOPS))
    literals = strict_json(bounded(TABLE))
    literal_ids = {row['id'] for row in literals['literals']}
    sources = {name: bounded(ROOT / name).decode('utf-8') for name in STOP_SOURCE_FILES}
    words = holly_words(sources['src/db_holly.c'])
    pvr = pvr_words(bounded(PUBLIC_HEADER).decode('utf-8'))
    rows = check_stops(table, literal_ids, sources, words, pvr)
    suite = suite_text()
    suite_rows = check_stop_suite(table, suite)
    assert suite_rows == rows, 'stop rows missing from the suite tables'
    controls = 0
    planted = suite.replace('ST(0xA05F6930, 4, 0x00000020)', 'ST(0xA05F6930, 4, 0x00000021)', 1)
    assert planted != suite, 'planted suite unchanged'
    try:
        check_stop_suite(table, planted)
    except TableError as error:
        assert error.reason.startswith('stop rows of the suite differ from the stop table'), error.reason
        print('CONTROL planted-stops-suite-disagreement refused: %s' % error.reason)
        controls += 1
    else:
        raise AssertionError('control accepted: planted-stops-suite-disagreement')
    for name, mutated, reason in planted_stops(table):
        try:
            check_stops(mutated, literal_ids, sources, words, pvr)
        except TableError as error:
            assert error.reason.startswith(reason), (name, error.reason)
            print('CONTROL %s refused: %s' % (name, error.reason))
            controls += 1
            continue
        raise AssertionError('control accepted: ' + name)
    probe = probe_text()
    probe_count = check_probe_rows(table, probe)
    changed = probe.replace('UINT32_C(0xA05F6930), UINT32_C(0x00000020)', 'UINT32_C(0xA05F6930), UINT32_C(0x00000021)', 1)
    assert changed != probe, 'planted probe unchanged'
    try:
        check_probe_rows(table, changed)
    except TableError as error:
        assert error.reason.startswith('probe rows differ from the stop table'), error.reason
        print('CONTROL planted-probe-row-disagreement refused: %s' % error.reason)
        controls += 1
    else:
        raise AssertionError('control accepted: planted-probe-row-disagreement')
    assert controls == EXPECTED_STOPS_CONTROLS, 'ran %d stop controls, expected %d' % (controls, EXPECTED_STOPS_CONTROLS)
    print('GROUP stops-table pass rows=%d suite_rows=%d probe_rows=%d controls=%d' % (rows, suite_rows, probe_count, controls))


MUTANTS = ROOT / 'tests/fixtures/sh4/holly_mutants.json'
ASYMMETRY = ROOT / 'tests/fixtures/sh4/holly_asymmetry.json'
CORE_DIR = ROOT / 'src'
EXPECTED_MUTANT_CONTROLS = 9
EXPECTED_RETAINED = 45
EXPECTED_EXCLUDED = 3
MUTANT_TOP_KEYS = {'schema', 'note', 'rows', 'excluded'}
MUTANT_ROW_KEYS = {'id', 'file', 'anchor', 'replacement', 'group', 'case', 'status', 'lands_with', 'non_equivalence', 'repinned'}
EXCLUDED_KEYS = {'id', 'file', 'anchor', 'replacement', 'kind', 'reason'}
MUTANT_STATUS = ('existing-code', 'pending-core', 'dropped')
MUTANT_GROUPS = ('bits', 'schedule', 'status', 'reenter', 'latch', 'ack', 'levels', 'accept-matrix', 'slot', 'priority', 'determinism',
                 'entry-state', 'stops', 'profiles', 'scanout', 'outside')
LANDS_WITH = ('stops', 'clock-mask', 'scanout', 'determinism', 'rounding-case')
CORE_FILES = ('src/db_holly.c', 'src/db_cpu.c', 'src/dreamblast.c', 'src/db_internal.h')
ROUNDING_MUTANTS = ('ceil-plus-25',)
ASYM_TOP_KEYS = {'schema', 'note', 'pairs', 'loads', 'mask_rows', 'imask_rows', 'sentinels', 'exemptions'}
ASYM_ROW_KEYS = {'pairs': {'case', 'word', 'out', 'in', 'state', 'lands_with'}, 'loads': {'case', 'word', 'columns', 'state', 'lands_with'},
                 'mask_rows': {'case', 'address_low', 'intevt', 'iml', 'state'}, 'imask_rows': {'case', 'level', 'imask', 'enters', 'state'},
                 'sentinels': {'array', 'slots', 'values', 'introduced_in'}}
ASYM_STATES = ('pinned', 'planned', 'control', 'patched')
EXEMPTION_RULES = {'pairs': 'in-differs-out', 'mask_rows': 'iml-values-distinct', 'sentinels': 'sentinel-non-uniform'}
LEVEL_OF_MASK = {0x6930: 6, 0x6920: 4, 0x6910: 2}


def core_texts():
    """Core file name (as src/NAME) to text: every source file plus the internal header, as the mutation lane reads them."""
    names = sorted(path.name for path in CORE_DIR.glob('*.c')) + ['db_internal.h']
    return {'src/' + name: bounded(CORE_DIR / name).decode('utf-8') for name in names}


def anchor_count(core, text):
    return sum(part.count(text) for part in core.values())


def check_mutants(table, core, asymmetry, suite=None):
    if not isinstance(table, dict) or set(table) != MUTANT_TOP_KEYS or table['schema'] != 1 or not isinstance(table['note'], str):
        raise TableError('mutant table header differs')
    rows, excluded = table['rows'], table['excluded']
    if not isinstance(rows, list) or not isinstance(excluded, list):
        raise TableError('mutant rows are not lists')
    seen = set()
    for row in rows:
        label = row.get('id', '?') if isinstance(row, dict) else '?'
        if not isinstance(row, dict) or set(row) != MUTANT_ROW_KEYS:
            raise TableError('mutant row field set differs', label)
        if not KEBAB.fullmatch(row['id']):
            raise TableError('mutant id is not kebab case', label)
        if row['id'] in seen:
            raise TableError('duplicate mutant id', label)
        seen.add(row['id'])
        if row['status'] not in MUTANT_STATUS or row['group'] not in MUTANT_GROUPS:
            raise TableError('unknown mutant status or group', label)
        if not isinstance(row['non_equivalence'], str) or len(row['non_equivalence']) < 40:
            raise TableError('non-equivalence reason missing or too short', label)
        repinned = row['repinned']
        if not isinstance(repinned, list) or any(not isinstance(item, dict) or set(item) != {'from', 'to', 'reason'} or
                                                 not all(isinstance(value, str) and value for value in item.values()) for item in repinned):
            raise TableError('repinned entry is not a from, to and reason record', label)
        if row['status'] == 'pending-core':
            if row['lands_with'] not in LANDS_WITH or not isinstance(row['case'], str):
                raise TableError('pending row lacks its landing label or its case', label)
            parts = (row['file'], row['anchor'], row['replacement'])
            if any(part is not None for part in parts) and (any(part is None for part in parts) or anchor_count(core, row['anchor']) > 1):
                raise TableError('pending row anchor is partial or matches more than once', label)
        else:
            if row['lands_with'] is not None:
                raise TableError('only a pending row names a landing label', label)
            if row['status'] == 'dropped' and not repinned:
                raise TableError('dropped row lacks its repinned reason', label)
        if row['status'] == 'existing-code':
            if row['file'] not in CORE_FILES or not isinstance(row['anchor'], str) or not row['anchor'] or \
                    not isinstance(row['replacement'], str) or row['replacement'] == row['anchor']:
                raise TableError('existing-code row lacks a file, an anchor or a changed replacement', label)
            found = anchor_count(core, row['anchor'])
            if found != 1 or core[row['file']].count(row['anchor']) != 1:
                raise TableError('mutant anchor does not match exactly once', '%s matches %d times' % (label, found))
            if suite is not None and '"%s"' % row['case'] not in suite:
                raise TableError('existing-code mutant case is not in the suite yet: mark the row pending until it lands', label)
    if len(rows) != EXPECTED_RETAINED:
        raise TableError('retained mutant count differs', '%d, expected %d' % (len(rows), EXPECTED_RETAINED))
    for row in excluded:
        label = row.get('id', '?') if isinstance(row, dict) else '?'
        if not isinstance(row, dict) or set(row) != EXCLUDED_KEYS or row['kind'] != 'equivalent':
            raise TableError('excluded row field set differs', label)
        if row['id'] in seen:
            raise TableError('duplicate mutant id', label)
        seen.add(row['id'])
        if row['file'] not in CORE_FILES or anchor_count(core, row['anchor']) != 1 or core[row['file']].count(row['anchor']) != 1:
            raise TableError('excluded anchor does not match exactly once', label)
        if not isinstance(row['reason'], str) or len(row['reason']) < 40:
            raise TableError('excluded reason missing or too short', label)
    if len(excluded) != EXPECTED_EXCLUDED:
        raise TableError('excluded equivalent count differs', '%d, expected %d' % (len(excluded), EXPECTED_EXCLUDED))
    for text in strings(table):
        if PHRASES.search(text) or LEAK.search(text):
            raise TableError('private identifier, path or forbidden phrase in a mutant table string', text[:40])
    by_case = {item['case']: item for item in asymmetry['loads']}
    for row in rows:
        if row['id'] in ROUNDING_MUTANTS:
            load = by_case.get(row['case'])
            if load is None:
                raise TableError('rounding mutant case has no LOAD row', row['id'])
            if load['columns'] % 3 == 0:
                raise TableError('rounding mutant is bound to a case whose column count is a multiple of three', row['id'])
    return len(rows), len(excluded)


def suite_arrays(text):
    helpers = timer_helpers()
    result = {}
    for name in sorted(set(re.findall(r'static const uint16_t (suite_\w+_words)\[\]', text))):
        body = helpers.table_body(text, name)
        # The note comment that may follow the id and text comment of a word is read with it (the sentinel slots name their mailbox word there).
        items = re.findall(r'UINT16_C\(0x([0-9A-Fa-f]{4})\)\s*,?\s*/\*\s*(.*?)\s*\*/(?:\s*/\*\s*(.*?)\s*\*/)?', body)
        result[name] = [(int(word, 16), comment.partition(' | ')[0], (comment + ' ' + note).strip()) for word, comment, note in items]
    return result


def array_word(items, low, high):
    lows = [word for word, ident, _ in items if ident == low]
    highs = [word for word, ident, _ in items if ident == high]
    if len(lows) != 1 or len(highs) != 1:
        return None
    return (highs[0] << 16) | lows[0]


def row_body(text, name):
    for match in TABLE_HEAD.finditer(text):
        if match.group(1) == name:
            return text[match.end():text.index('\n};', match.end())]
    raise TableError('suite row table not found', name)


def suite_pair_words(text):
    found = {int(token, 16) for token in re.findall(r'bits_pair\(UINT32_C\((0x[0-9A-Fa-f]{8})\)', text)}
    found |= {int(token, 16) for token in re.findall(r'^#define SUITE_PAIR_\w+ +UINT32_C\((0x[0-9A-Fa-f]{8})\)', text, re.M)}
    found |= {int(token, 16) for token in re.findall(r'\{"[a-z0-9-]+", UINT32_C\((0x[0-9A-Fa-f]{8})\)', row_body(text, 'neg_rows'))}
    found |= {int(token, 16) for token in re.findall(r'(?:sched_pair|lines_pair)\("[^"]*", UINT32_C\((0x[0-9A-Fa-f]{8})\)', text)}
    found |= {int(token, 16) for token in re.findall(r'UINT32_C\((0x[0-9A-Fa-f]{8})\); patches\[\d+\]\.wide = 1; /\* guest-vint-pair', text)}
    return found


def suite_mask_rows(text, arrays):
    iml = array_word(arrays['suite_main_words'], 'data:iml6-value-lo', 'data:iml6-value-hi')
    rows = {}
    for name, low, constant in re.findall(r'\{"(\w+)", UINT32_C\((0x[0-9A-Fa-f]+)\), (SUITE_INTEVT_LEVEL\d)\}', row_body(text, 'level_rows')):
        rows[name] = (int(low, 16), suite_define(text, constant), iml)
    return rows


def suite_imask_rows(text):
    rows = {}
    for name, low, sr, enters in re.findall(r'\{"([a-z0-9-]+)", UINT32_C\((0x[0-9A-Fa-f]+)\), UINT32_C\((0x[0-9A-Fa-f]+)\), (\d+)U\}',
                                            row_body(text, 'accept_rows')):
        if int(sr, 16) & ~0xF0 != 0 or int(low, 16) not in LEVEL_OF_MASK:
            raise TableError('suite accept row is not a mask address and an IMASK nibble', name)
        rows[name] = (LEVEL_OF_MASK[int(low, 16)], (int(sr, 16) >> 4) & 15, int(enters))
    return rows


def exempt_subjects(asymmetry, scope):
    return {subject for item in asymmetry['exemptions'] if item['scope'] == scope for subject in item['subjects']}


def check_asymmetry(asym, text):
    if not isinstance(asym, dict) or set(asym) != ASYM_TOP_KEYS or asym['schema'] != 1 or not isinstance(asym['note'], str):
        raise TableError('asymmetry header differs')
    for scope, keys in ASYM_ROW_KEYS.items():
        rows = asym[scope]
        if not isinstance(rows, list) or not rows:
            raise TableError('asymmetry rows are missing', scope)
        for row in rows:
            optional = {'lands_with'}
            if not isinstance(row, dict) or not (keys - optional) <= set(row) <= keys:
                raise TableError('asymmetry row field set differs', scope)
            if scope != 'sentinels' and row['state'] not in ASYM_STATES:
                raise TableError('unknown asymmetry state', scope)
            if scope in ('pairs', 'loads') and (row['state'] == 'planned') != ('lands_with' in row):
                raise TableError('only a planned row names its landing label', scope)
    exemptions = asym['exemptions']
    present = {'pairs': {row['case'] for row in asym['pairs']}, 'mask_rows': {row['case'] for row in asym['mask_rows']},
               'sentinels': {row['array'] for row in asym['sentinels']}}
    for item in exemptions:
        if not isinstance(item, dict) or set(item) != {'scope', 'subjects', 'rule', 'reason'} or item['scope'] not in EXEMPTION_RULES or \
                item['rule'] != EXEMPTION_RULES[item['scope']] or not isinstance(item['reason'], str) or len(item['reason']) < 40:
            raise TableError('exemption record differs')
        if not item['subjects'] or any(subject not in present[item['scope']] for subject in item['subjects']):
            raise TableError('exemption names no row', item['scope'])
    # Rules inside the fixture come before the comparison with the suite, so each planted defect shows its own reason.
    exempt_pairs = exempt_subjects(asym, 'pairs')
    for row in asym['pairs']:
        word = hex_number(row['word'], row['case'])
        if row['out'] != (word >> 16) & 0x3FF or row['in'] != word & 0x3FF:
            raise TableError('pair fields differ from the word', row['case'])
        if row['in'] == row['out'] and row['case'] not in exempt_pairs:
            raise TableError('guest pair has in equal to out', row['case'])
    for row in asym['loads']:
        word = hex_number(row['word'], row['case'])
        if row['columns'] != (word & 0x3FF) + 1:
            raise TableError('LOAD column count differs from the word', row['case'])
    exempt_masks = exempt_subjects(asym, 'mask_rows')
    masks = asym['mask_rows']
    for index, row in enumerate(masks):
        for other in masks[index + 1:]:
            if row['iml'] == other['iml'] and not (row['case'] in exempt_masks and other['case'] in exempt_masks):
                raise TableError('IML value is duplicated across mask rows', '%s %s' % (row['case'], other['case']))
    levels = {}
    for row in asym['imask_rows']:
        used = levels.setdefault(row['level'], set())
        if row['imask'] in used:
            raise TableError('IMASK value is duplicated within a level', '%s %d' % (row['case'], row['imask']))
        used.add(row['imask'])
    exempt_arrays = exempt_subjects(asym, 'sentinels')
    for row in asym['sentinels']:
        if len(row['slots']) != len(row['values']):
            raise TableError('sentinel slots and values differ in length', row['array'])
        if len(row['values']) >= 2 and len(set(row['values'])) == 1 and row['array'] not in exempt_arrays:
            raise TableError('sentinel set is uniform outside the named exemptions', row['array'])
    # Comparison with the parsed suite.
    arrays = suite_arrays(text)
    pair_words = suite_pair_words(text)
    pinned_pairs = {hex_number(row['word'], row['case']) for row in asym['pairs'] if row['state'] == 'pinned'}
    if pinned_pairs != pair_words:
        raise TableError('asymmetry data disagrees with the suite: pair words', '%s' % sorted(pinned_pairs ^ pair_words))
    for row in asym['pairs']:
        if row['state'] == 'planned' and hex_number(row['word'], row['case']) in pair_words:
            raise TableError('asymmetry data disagrees with the suite: a planned pair is already in the suite', row['case'])
    suite_loads = {name: array_word(items, 'data:load-vga-lo', 'data:load-vga-hi') for name, items in arrays.items()}
    suite_loads = {name: word for name, word in suite_loads.items() if word is not None}
    pinned_loads = {row['case']: hex_number(row['word'], row['case']) for row in asym['loads'] if row['state'] == 'pinned'}
    if pinned_loads != suite_loads:
        raise TableError('asymmetry data disagrees with the suite: LOAD words', '%s' % sorted(set(pinned_loads.items()) ^ set(suite_loads.items())))
    suite_patched = {}
    for define in re.findall(r'^#define SUITE_LOAD_STAT_\d+ +UINT32_C\((0x[0-9A-Fa-f]{8})\)', text, re.M):
        suite_patched[int(define, 16)] = (int(define, 16) & 0x3FF) + 1
    patched = {hex_number(row['word'], row['case']): row['columns'] for row in asym['loads'] if row['state'] == 'patched'}
    if any(suite_patched.get(word) != columns for word, columns in patched.items()):
        raise TableError('asymmetry data disagrees with the suite: a patched LOAD word is not a patched suite load', '%s' % sorted(patched))
    parsed_masks = suite_mask_rows(text, arrays)
    fixture_masks = {row['case']: (hex_number(row['address_low'], row['case']), hex_number(row['intevt'], row['case']),
                                   hex_number(row['iml'], row['case'])) for row in asym['mask_rows'] if row['state'] == 'pinned'}
    if fixture_masks != parsed_masks:
        raise TableError('asymmetry data disagrees with the suite: mask rows')
    parsed_imask = suite_imask_rows(text)
    fixture_imask = {row['case']: (row['level'], row['imask'], row['enters']) for row in asym['imask_rows'] if row['state'] == 'pinned'}
    if fixture_imask != parsed_imask:
        raise TableError('asymmetry data disagrees with the suite: IMASK rows')
    sentinel_word = suite_define(text, 'SUITE_SENTINEL')
    parsed_sentinels = {}
    for name, items in arrays.items():
        slots = [int(slot) for _, _, comment in items for slot in re.findall(r'sentinel at mailbox word (\d+)', comment)]
        parsed_sentinels[name] = (slots, [sentinel_word] * len(slots))
    fixture_sentinels = {row['array']: row for row in asym['sentinels']}
    missing = sorted(set(parsed_sentinels) - set(fixture_sentinels))
    if missing:
        raise TableError('asymmetry data disagrees with the suite: a guest array has no sentinel row', ','.join(missing))
    for name, row in fixture_sentinels.items():
        if name not in parsed_sentinels:
            if row['introduced_in'] == 'base':
                raise TableError('asymmetry data disagrees with the suite: a base sentinel row names no array', name)
            continue
        if row['introduced_in'] not in ('base', 'phase') or \
                (row['slots'], [hex_number(value, name) for value in row['values']]) != parsed_sentinels[name]:
            raise TableError('asymmetry data disagrees with the suite: sentinel slots or values', name)
    for text_value in strings(asym):
        if PHRASES.search(text_value) or LEAK.search(text_value):
            raise TableError('private identifier, path or forbidden phrase in an asymmetry string', text_value[:40])
    return {key: len(asym[key]) for key in ('pairs', 'loads', 'mask_rows', 'imask_rows', 'sentinels')}


def planted_mutants(mutants, asym):
    cases = []
    def fresh():
        return copy.deepcopy(mutants), copy.deepcopy(asym)
    m, a = fresh()
    m['rows'][1]['id'] = m['rows'][0]['id']
    cases.append(('planted-mutants-duplicate-id', m, a, 'duplicate mutant id'))
    m, a = fresh()
    m['rows'][0]['anchor'] = m['rows'][0]['anchor'] + ' /* no such text */'
    cases.append(('planted-mutants-zero-match-anchor', m, a, 'mutant anchor does not match exactly once'))
    m, a = fresh()
    next(row for row in m['rows'] if row['id'] == 'ceil-plus-25')['case'] = 'first-line'
    a['loads'].append({'case': 'first-line', 'word': '0x020C0359', 'columns': 858, 'state': 'patched'})
    cases.append(('planted-mutants-rounding-858', m, a, 'rounding mutant is bound to a case whose column count is a multiple of three'))
    m, a = fresh()
    next(row for row in m['rows'] if row['id'] == 'status-write-accepted')['case'] = 'no-such-case'
    cases.append(('planted-mutants-case-not-in-suite', m, a, 'existing-code mutant case is not in the suite yet'))
    m, a = fresh()
    pair = next(row for row in a['pairs'] if row['case'] == 'pair-a')
    pair['word'], pair['in'] = '0x01040104', 260
    pair['out'] = 260
    cases.append(('planted-asymmetry-equal-in-out', m, a, 'guest pair has in equal to out'))
    m, a = fresh()
    a['exemptions'] = [item for item in a['exemptions'] if item['scope'] != 'sentinels']
    cases.append(('planted-asymmetry-uniform-sentinel', m, a, 'sentinel set is uniform outside the named exemptions'))
    m, a = fresh()
    next(row for row in a['loads'] if row['case'] == 'suite_main_words').update({'word': '0x020C035A', 'columns': 859})
    cases.append(('planted-asymmetry-suite-disagreement', m, a, 'asymmetry data disagrees with the suite'))
    m, a = fresh()
    a['exemptions'] = [item for item in a['exemptions'] if item['scope'] != 'mask_rows']
    cases.append(('planted-asymmetry-duplicate-iml', m, a, 'IML value is duplicated across mask rows'))
    m, a = fresh()
    next(row for row in a['imask_rows'] if row['case'] == 'l6-imask6')['imask'] = 5
    cases.append(('planted-asymmetry-duplicate-imask', m, a, 'IMASK value is duplicated within a level'))
    return cases


def mutants_group():
    mutants = strict_json(bounded(MUTANTS))
    asym = strict_json(bounded(ASYMMETRY))
    text = suite_text()
    core = core_texts()
    counts = check_asymmetry(asym, text)
    retained, excluded = check_mutants(mutants, core, asym, text)
    controls = 0
    for name, mutated, mutated_asym, reason in planted_mutants(mutants, asym):
        try:
            check_asymmetry(mutated_asym, text)
            check_mutants(mutated, core, mutated_asym, text)
        except TableError as error:
            assert error.reason.startswith(reason), (name, error.reason)
            print('CONTROL %s refused: %s' % (name, error.reason))
            controls += 1
            continue
        raise AssertionError('control accepted: ' + name)
    assert controls == EXPECTED_MUTANT_CONTROLS, 'ran %d mutant controls, expected %d' % (controls, EXPECTED_MUTANT_CONTROLS)
    print('MUTANTS retained=%d excluded=%d pairs=%d loads=%d masks=%d imasks=%d sentinels=%d' % (
        retained, excluded, counts['pairs'], counts['loads'], counts['mask_rows'], counts['imask_rows'], counts['sentinels']))
    print('GROUP mutants-table pass controls=%d' % controls)


# ---- status sweep ---------------------------------------------------------------------------------
# Every row of the guest read table of the C suite (stat_rows) is recomputed here through the independent model: the line field of
# the status word at the three counts d, d + 1 and d + 2 after the anchor (d = 2 k + 2, k the spin count), or bit 3 and bit 4 of the
# interrupt status word for a row that reads it. The two column counts must cover every boundary named below.
EXPECTED_SWEEP_CONTROLS = 3
SWEEP_ROW = re.compile(r'\{"([a-z0-9-]+)", UINT32_C\((0x[0-9A-Fa-f]+)\), UINT32_C\((\d+)\), \{(\d+)U, (\d+)U, (\d+)U\}, (\d+)U, '
                       r'(SUITE_LOAD_STAT_\d+), (SUITE_PAIR_STAT_\w)\}')
SWEEP_BOUNDARY_LINES = {858: {0, 1, 20, 21, 259, 260, 261, 523, 524}, 859: {0, 1, 20, 21, 25, 26, 259, 260, 261, 523, 524}}


def check_sweep(text, table):
    model = load_module('spg_model_for_sweep', MODEL)
    c = model.table_constants(table)
    body = row_body(text, 'stat_rows')
    rows = SWEEP_ROW.findall(body)
    if len(rows) != len([line for line in body.splitlines() if line.strip()]):
        raise TableError('status sweep row does not parse')
    seen = {858: set(), 859: set()}
    for name, address, spin, first, second, third, before, load_name, pair_name in rows:
        load, pair = suite_define(text, load_name), suite_define(text, pair_name)
        hcount, vcount = model.split_load(load)
        in_line, out_line = model.split_vint(pair)
        reads = [int(first), int(second), int(third)]
        counts = [2 * int(spin) + 2 + step for step in range(3)]
        if int(address, 16) == 0x810C:
            wanted = [model.status_line(c, load, count) for count in counts]
            seen[hcount + 1].update(wanted)
        elif int(address, 16) == 0x6900:
            wanted = [(16 if count >= model.event_offset(c, hcount, vcount, out_line, 0) else 0) |
                      (8 if count >= model.event_offset(c, hcount, vcount, in_line, 0) else 0) for count in counts]
        else:
            raise TableError('status sweep row reads another address', name)
        if reads != wanted or int(before) != 0 or hcount + 1 not in seen:
            raise TableError('status sweep row differs from the model', '%s: %s, model %s' % (name, reads, wanted))
    for columns, lines in SWEEP_BOUNDARY_LINES.items():
        if not lines <= seen[columns]:
            raise TableError('status sweep misses a boundary line', '%d columns: %s' % (columns, sorted(lines - seen[columns])))
    return len(rows)


def sweep_group():
    table = strict_json(bounded(TABLE))
    text = suite_text()
    rows = check_sweep(text, table)
    controls = 0
    dropped = re.search(r'^    \{"sweep-859-in-260".*\n', text, re.M).group(0)
    for name, mutated in (
            ('planted-sweep-line-off-by-one', text.replace('UINT32_C(66732), {20U, 21U, 21U}', 'UINT32_C(66732), {20U, 21U, 22U}', 1)),
            ('planted-sweep-wrong-columns', text.replace('UINT32_C(3180), {0U, 1U, 1U}, 0U, SUITE_LOAD_STAT_859', 'UINT32_C(3180), {0U, 1U, 1U}, 0U, SUITE_LOAD_STAT_858', 1)),
            ('planted-sweep-boundary-dropped', text.replace(dropped, '', 1))):
        assert mutated != text, 'planted text unchanged: ' + name
        try:
            check_sweep(mutated, table)
        except TableError as error:
            assert error.reason.startswith('status sweep'), (name, error.reason)
            print('CONTROL %s refused: %s' % (name, error.reason))
            controls += 1
            continue
        raise AssertionError('control accepted: ' + name)
    assert controls == EXPECTED_SWEEP_CONTROLS, 'ran %d sweep controls, expected %d' % (controls, EXPECTED_SWEEP_CONTROLS)
    print('SWEEP rows=%d' % rows)
    print('GROUP sweep pass controls=%d' % controls)


# ---- cross-assembly (local tier) -----------------------------------------------------------------
# Every word array of the suite carries a comment `ID | TEXT` per word. The TEXT of a core: word is the hand-written mnemonic; a
# data: word is a halfword of the literal pool. The assembler text is taken from those comments, never regenerated from the words.
CROSSCHECK_GUESTS = ('suite_main_words', 'suite_clock_prologue_words', 'suite_stops_words')
PAREN = re.compile(r'(^|\s)\(')


def cross_tools(prefix):
    for name in ('sh-elf-as', 'sh-elf-objdump'):
        assert (prefix / name).is_file(), 'cross-assembly tool missing (a missing tool is a failure, never a skip): ' + name


def cross_compare(expected, observed, name):
    assert len(observed) == len(expected), 'cross-assembly word count of %s: %d != %d' % (name, len(observed), len(expected))
    for index, (want, got) in enumerate(zip(expected, observed)):
        assert want == got, 'cross-assembly mismatch in %s at %d: expected %04X, assembler gave %04X' % (name, index, want, got)


def cross_guests(text):
    """name -> [(word, id, text)] for every suite word array; a mnemonic with a parenthetical note is refused."""
    helpers = timer_helpers()
    guests = {}
    for name in sorted(set(re.findall(r'static const uint16_t (suite_\w+_words)\[\]', text))):
        body = helpers.table_body(text, name)
        items = re.findall(r'UINT16_C\(0x([0-9A-Fa-f]{4})\)\s*,?\s*/\*\s*(.*?)\s*\*/', body)
        assert len(items) == len(re.findall(r'UINT16_C\(', body)), 'word without an id | text comment: ' + name
        rows = []
        for word, comment in items:
            ident, separator, mnemonic = comment.partition(' | ')
            assert separator and mnemonic, 'word comment is not "ID | ASM": ' + name
            assert PAREN.search(mnemonic) is None, 'mnemonic field carries a parenthetical in %s: %s' % (name, comment[:60])
            rows.append((int(word, 16), ident, mnemonic))
        guests[name] = rows
    return guests


def cross_source(items):
    """Assembler text of one guest: the hand-written mnemonic of each core: word, a .short of each data: halfword."""
    lines = []
    for index, (word, ident, mnemonic) in enumerate(items):
        # The manual writes the PC-relative displacement as @(N,pc), a byte offset from the aligned PC plus 4; the assembler takes
        # an address expression relative to this instruction, so the same target is spelled out from the instruction position.
        found = re.fullmatch(r'(mov\.[lw]|mova) @\((\d+),pc\),(\w+)', mnemonic)
        if found is not None:
            position = 2 * index
            base = position if found.group(1) == 'mov.w' else position & ~3
            mnemonic = '%s .+%d,%s' % (found.group(1), base + 4 + int(found.group(2)) - position, found.group(3))
        if ident.startswith('data:'):
            written = re.fullmatch(r'\.word 0x([0-9A-Fa-f]+)', mnemonic)
            assert written is None or int(written.group(1), 16) == word, 'data text differs from its committed halfword: ' + mnemonic
            lines.append(' .short 0x%04X\n' % word)
        else:
            lines.append(' %s\n' % mnemonic)
    return ' .text\n' + ''.join(lines)


def crosscheck(toolchain):
    tools = timer_helpers()
    artifact = load_module('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
    prefix = Path(toolchain) / 'prefix/bin'
    assembler, objdump = prefix / 'sh-elf-as', prefix / 'sh-elf-objdump'
    cross_tools(prefix)
    guests = cross_guests(suite_text() + '\n' + probe_text())
    for name in CROSSCHECK_GUESTS:
        assert name in guests, 'guest inventory lacks ' + name
    total = 0
    observed_by_name = {}
    with tempfile.TemporaryDirectory(prefix='dreamblast-holly-xs-') as temporary:
        for name, items in guests.items():
            source, obj = Path(temporary) / (name + '.s'), Path(temporary) / (name + '.o')
            source.write_text(cross_source(items))
            result = artifact.execute([assembler, '-isa=sh4', '-little', '-o', obj, source], timeout=30)
            assert result.returncode == 0, 'sh-elf-as failed on %s: %s' % (name, result.stderr[-400:])
            result = artifact.execute([objdump, '-d', '-z', obj], timeout=30)
            assert result.returncode == 0, 'sh-elf-objdump failed on %s: %s' % (name, result.stdout[-100:] + result.stderr[-400:])
            observed = tools.disassemble(result.stdout)
            cross_compare([word for word, _, _ in guests[name]], observed, name)
            observed_by_name[name] = observed
            total += len(items)
        # controls: a wrong word, a parenthetical note and a missing tool are rejected, never passed
        name = 'suite_main_words'
        changed = [word for word, _, _ in guests[name]]
        changed[0] ^= 0x0100
        try:
            cross_compare(changed, observed_by_name[name], name)
        except AssertionError as error:
            print('CONTROL wrong-word rejected: ' + str(error)[:80])
        else:
            raise RuntimeError('Cross-check accepted a wrong word')
        noted = suite_text().replace('/* core:nop | nop */', '/* core:nop | nop (a note) */', 1)
        assert noted != suite_text(), 'planted note unchanged'
        try:
            cross_guests(noted)
        except AssertionError as error:
            print('CONTROL parenthetical-note rejected: ' + str(error)[:80])
        else:
            raise RuntimeError('Cross-check accepted a parenthetical note')
        try:
            cross_tools(Path(temporary) / 'absent/prefix/bin')
        except AssertionError as error:
            print('CONTROL missing-tool rejected: ' + str(error)[:96])
        else:
            raise RuntimeError('Cross-check accepted a missing tool')
    print('PASS: holly_encoding_crosscheck guests=%d words=%d controls=3/3 rejected' % (len(guests), total))


GROUPS = {'table': table_group, 'model': model_group, 'gate': gate_group, 'suite': suite_group, 'words': words_group,
          'stops-table': stops_group, 'mutants-table': mutants_group, 'sweep': sweep_group}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=['provenance', 'crosscheck'] + sorted(GROUPS), default='provenance')
    parser.add_argument('--toolchain', type=Path)
    args = parser.parse_args()
    if args.group == 'crosscheck':
        assert args.toolchain is not None, 'the crosscheck group needs --toolchain'
        crosscheck(args.toolchain)
        return 0
    for name in (sorted(GROUPS) if args.group == 'provenance' else [args.group]):
        GROUPS[name]()
    return 0


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except TableError as error:
        print('FAIL: holly_provenance: %s %s' % (error.reason, error.detail))
        raise SystemExit(1)
