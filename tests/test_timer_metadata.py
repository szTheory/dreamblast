"""Admit the TMU0 timer evidence (stdlib only, run as python3 -I with asserts on).

Group mutation (portable): ten exact-once textual mutations of a scratch copy of the Core are each
required to fail the timer suite in the group that is meant to catch them, with a baseline control,
lane self-controls and the explicit observer refusal asserted present exactly once.
Group provenance (portable): the word arrays of tests/test_timer_state.c and the installed consumer,
the suite-only tables, the literal table and the pre-timer P4 baseline agree with
tests/fixtures/sh4/timer.json; every counted mutation control is rejected.
Group crosscheck (local tier): sh-elf-as words equal every guest array; a missing tool fails.
Semantic truth stays in the C suite; this file only admits what the suite and consumer execute."""
import argparse
import concurrent.futures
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
FIXTURES = ROOT / 'tests/fixtures/sh4'
REVIEWED_PIN = '3d41cd0f8a1d73cf9bb1246c7f85de98d5c8ee7850b606056f3f71f73826bfab'
PORTABLE_SUITES = ('timer_mutation_lane', 'timer_provenance', 'timer_state', 'timer_state_probe')
LOCAL_SUITES = ('timer_encoding_crosscheck',)
EXPECTED_CONTROLS = 13  # counted mutation controls of the provenance group; removing one must change this number
EXPECTED_MUTANTS = 10
EXPECTED_SELF_CONTROLS = 5
RIGHTS = {'code': 'original-local-authorized', 'assets': 'none', 'generated_binary': 'original-local-authorized',
          'redistribution': 'not-authorized-pending-owner-decision'}
CC_FLAGS = ['-std=c17', '-O1', '-Wall', '-Wextra', '-Wpedantic']
CHILD_TIMEOUT = 60
REFUSAL_LINE = 'if (kind == DB_MEMORY_SYSTEM || kind == DB_MEMORY_HOLLY) return DB_INVALID_ARGUMENT;'

# (id, anchor text, replacement, group that must catch it). Every anchor must occur exactly once in the Core.
MUTATIONS = [
    ('vector-offset', '#define DB_VECTOR_INTERRUPT UINT32_C(0x600)', '#define DB_VECTOR_INTERRUPT UINT32_C(0x400)', 'tracer'),
    ('imask-compare', '((machine->tmu_ipra >> 12U) & 15U) > ((machine->sr >> 4U) & 15U)',
     '((machine->tmu_ipra >> 12U) & 15U) >= ((machine->sr >> 4U) & 15U)', 'accept-matrix'),
    ('divisor-4-to-16', 'static const uint32_t tmu_ticks[3] = {16U, 64U, 256U};',
     'static const uint32_t tmu_ticks[3] = {64U, 64U, 256U};', 'tracer'),
    ('no-reload', 'machine->tmu_tcnt = machine->tmu_tcor;', ';', 'period'),
    ('spc-off-by-two', 'machine->state.pc = enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT);',
     'machine->state.pc = enter_exception(machine, machine->state.pc + 2U, DB_VECTOR_INTERRUPT);', 'tracer'),
    ('no-bank-swap-on-entry', 'set_sr(machine, compose_sr(machine) | DB_SR_MD | DB_SR_RB | DB_SR_BL);',
     'set_sr(machine, compose_sr(machine) | DB_SR_MD | DB_SR_BL);', 'tracer'),
    ('no-bank-swap-on-rte', 'set_sr(machine, machine->ssr); /* SR and bank are restored now',
     'set_sr(machine, machine->ssr | DB_SR_RB); /* SR and bank are restored now', 'tracer'),
    ('accept-in-delay-slot', 'if (machine->state.pending_branch == 0U && tmu_request(machine)) {',
     'if (tmu_request(machine)) {', 'slot'),
    ('unf-set-blocks-fire', 'if (machine->tmu_armed != 0U && machine->tmu_event <= machine->state.retired) {',
     'if (machine->tmu_armed != 0U && machine->tmu_event <= machine->state.retired && (machine->tmu_tcr & DB_TCR_UNF) == 0U) {',
     'coalesce'),
    ('tcnt-write-resync-dropped', 'if (machine->tmu_str0 != 0U) tmu_arm(machine, now + 1U);', ';', 'resync'),
]
FLIP_ANCHOR = 'length == 4U ? 4U : 0U, 1, 0, &index);'
FLIP_NEW = 'length == 4U ? 4U : 0U, 1, 1, &index);'


def bounded(path, maximum):
    with open(path, 'rb') as stream:
        data = stream.read(maximum + 1)
    assert len(data) <= maximum, 'input over its byte bound: ' + str(path)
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


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':')).encode()


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


# ---- C table extraction (comment-aware brace matching, bounded input) ----------------------
def table_body(source, name):
    match = re.search(r'\b' + re.escape(name) + r'\[\]\s*=\s*\{', source)
    assert match, 'table not found: ' + name
    index, depth = match.end(), 1
    start = index
    while depth:
        assert index < len(source), 'unterminated table: ' + name
        if source.startswith('/*', index):
            index = source.index('*/', index) + 2
            continue
        char = source[index]
        depth += 1 if char == '{' else -1 if char == '}' else 0
        index += 1
    return source[start:index - 1]


def table_names(source, prefix):
    return sorted(set(re.findall(r'\b(' + prefix + r'\w*)\[\]\s*=', source)))


def parse_words(body, name):
    items = re.findall(r'UINT16_C\(0x([0-9A-Fa-f]{4})\)\s*,?\s*/\*\s*(.*?)\s*\*/', body)
    assert len(items) == len(re.findall(r'UINT16_C\(', body)), 'word without an id comment: ' + name
    assert items, 'empty word table: ' + name
    result = []
    for word, comment in items:
        ident, separator, text = comment.partition(' | ')
        assert separator and text, 'word comment is not "ID | ASM": ' + name
        result.append((int(word, 16), ident))
    return result


def words_digest(words):
    return sha256(b''.join(word.to_bytes(2, 'little') for word, _ in words))


def strip_comments(text):
    return re.sub(r'\s+', ' ', re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)).strip()


def p4_lines(body):
    rows = re.findall(r'\{UINT16_C\(0x([0-9A-F]{4})\),\s*UINT32_C\(0x([0-9A-F]{8})\),\s*PROFILE_(SCENE|DIAG),\s*'
                      r'(DB_STOP_[A-Z_]+),\s*UINT32_C\(0x([0-9A-F]{8})\)\}', body)
    assert rows and len(rows) == body.count('{UINT16_C('), 'unparsed P4 rows'
    return ['P4 %s 0x%s 0x%s stop=%s fault=0x%s retired=0' % (profile.lower(), word, address, stop, fault)
            for word, address, profile, stop, fault in rows]


def value_rows(body):
    return re.findall(r'\{"(\w+)",\s*(\d+)U,\s*UINT32_C\(0x([0-9A-Fa-f]{8})\)\},?\s*(?:/\*\s*(.*?)\s*\*/)?', body)


def hex_values(value):
    """Every 0x... string inside a literal's value, however nested."""
    if isinstance(value, str):
        return [int(value, 16)] if re.fullmatch(r'0x[0-9A-Fa-f]+', value) else []
    if isinstance(value, dict):
        return [item for part in value.values() for item in hex_values(part)]
    if isinstance(value, list):
        return [item for part in value for item in hex_values(part)]
    return []


def check_expected_rows(suite, entries):
    """Total gate over every timer_field table of the suite (a table that is not gated, or a row that is not
    parsed, fails). A row carries either a literal id whose hex value equals the expected value, or a
    'derived:' tag with its one-line derivation; a row with neither fails. Text after 'derived:' is prose."""
    declared = sorted(re.findall(r'static const timer_field (\w+)\[\]\s*=', suite))
    assert declared == sorted(name for name in table_names(suite, 'suite_timer_') if name.endswith('_expected')), \
        'expected-table inventory'
    assert len(declared) >= 6, 'expected-table inventory is too small'
    linked = derived = 0
    for table in declared:
        body = table_body(suite, table)
        rows = value_rows(body)
        assert rows and len(rows) == body.count('{"'), 'unparsed expected rows: ' + table
        for field, index, value, comment in rows:
            ids, _, note = (comment or '').partition('derived:')
            compared = 0
            for token in re.findall(r'[a-z][a-z0-9]*(?:-[a-z0-9]+)+', ids):
                entry = entries.get(token)
                if entry is not None and hex_values(entry.get('value')):
                    assert int(value, 16) in hex_values(entry['value']), 'expected %s differs from literal %s' % (field, token)
                    compared += 1
            if compared:
                linked += 1
            else:
                assert len(note.strip()) >= 12, 'expected row %s.%s has neither a literal id nor a derived: tag' % (table, field)
                derived += 1
    return {'tables': len(declared), 'linked': linked, 'derived': derived}


def admit(record, context):
    literals, suite, consumer = context['literals'], context['suite'], context['consumer']
    system = context['system']
    # structure
    assert set(record) == {'schema', 'fixture_id', 'profile', 'sources', 'decode_table', 'time_model', 'controls', 'p4_baseline',
                           'recipe', 'expected_source', 'reference', 'rights_status', 'independence_limit',
                           'declared_simplifications', 'tiers'}, 'key inventory'
    assert record['schema'] == 1 and record['fixture_id'] == 'dreamblast-sh4-timer-v1'
    assert record['profile'] == 'dreamcast-direct-load-scene'
    assert record['recipe'] == {'command': 'sh scripts/check.sh', 'cross_toolchain': 'local tier only: sh-elf-as and sh-elf-objdump from the admitted Phase 9 toolchain (ctest timer_encoding_crosscheck)'}
    # sources and literal table
    sources = record['sources']
    assert set(sources) == {'literals', 'shared_arrays', 'suite_only'}, 'sources inventory'
    assert sources['literals'] == {'path': 'tests/fixtures/sh4/timer_literals.json', 'sha256': sha256(context['literals_bytes'])}, 'literals digest'
    assert set(literals) == {'schema', 'sources', 'kinds', 'literals', 'independence_limit', 'red_run'} and literals['schema'] == 1, 'literals keys'
    red = literals['red_run']
    assert isinstance(red, dict) and red['stop'] == 'DB_STOP_STORE_FAULT' and red['fault_address'] == '0xFFD00004' and \
        red['exit_code'] == 1, 'red_run missing or wrong'
    entries = {}
    for entry in literals['literals']:
        assert entry['id'] not in entries, 'duplicate literal id'
        entries[entry['id']] = entry
        assert entry['kind'] in ('M', 'S', 'D'), 'literal kind: ' + entry['id']
        source = entry.get('source')
        needed = ('document', 'section', 'page')
        assert entry['kind'] == 'D' or (isinstance(source, dict) and all(isinstance(source.get(key), str) and source[key] for key in needed)), \
            'missing citation: ' + entry['id']
    # decode table
    assert set(record['decode_table']) == {'system_rows', 'core_subset'} and \
        record['decode_table']['system_rows'] == 'mask and match of each entry of tests/fixtures/sh4/system_literals.json, resolved by id', 'decode table keys'
    core = {}
    for row in record['decode_table']['core_subset']:
        assert set(row) == {'name', 'mask', 'match', 'profiles', 'citation'}, 'core row keys'
        assert row['name'].startswith('core:') and row['name'] not in core
        core[row['name']] = (int(row['mask'], 16), int(row['match'], 16))
        assert row['citation'].startswith('f7c0729 src/dreamblast.c db_run decode chain'), 'core citation'
    system_entries = {entry['id']: entry for entry in system['literals'] if 'mask' in entry}

    def check_word(word, ident):
        if ident.startswith('data:'):
            return
        if ident.startswith('core:'):
            assert ident in core, 'unknown core id: ' + ident
            mask, match = core[ident]
            assert (word & mask) == match, 'word %04X is not %s' % (word, ident)
        else:
            entry = system_entries.get(ident)
            assert entry is not None, 'unknown system id: ' + ident
            assert (word & int(entry['mask'], 16)) == int(entry['match'], 16), 'word %04X is not %s' % (word, ident)

    # shared word arrays: suite and consumer copies must be identical and pinned
    suite_shared = table_names(suite, 'case_timer_')
    consumer_shared = table_names(consumer, 'case_timer_')
    assert suite_shared == consumer_shared == sorted(row['name'] for row in sources['shared_arrays']), 'shared array inventory'
    for row in sources['shared_arrays']:
        assert set(row) == {'name', 'words', 'data_words', 'suite_sha256', 'consumer_sha256'}, 'shared row keys'
        suite_words = parse_words(table_body(suite, row['name']), row['name'])
        consumer_words = parse_words(table_body(consumer, row['name']), row['name'])
        assert suite_words == consumer_words, 'consumer-copy divergence: ' + row['name']
        data = sum(1 for _, ident in suite_words if ident.startswith('data:'))
        assert row['words'] == len(suite_words) and row['data_words'] == data, 'word counts: ' + row['name']
        assert row['suite_sha256'] == words_digest(suite_words) and row['consumer_sha256'] == words_digest(consumer_words), 'digest: ' + row['name']
        for word, ident in suite_words:
            check_word(word, ident)
    # suite-only tables (digest only), plus the id-checked families
    suite_only = {row['name']: row for row in sources['suite_only']}
    assert len(suite_only) == len(sources['suite_only']), 'duplicate suite-only table'
    assert sorted(suite_only) == table_names(suite, 'suite_timer_'), 'suite-only inventory'
    assert not table_names(consumer, 'suite_timer_'), 'suite-only table leaked into the consumer'
    probe_names = [name for name in table_names(context['probe'], 'probe_timer_') if name.endswith('_words')]
    assert probe_names == ['probe_timer_period_words', 'probe_timer_stopped_words'], 'probe guest inventory'
    probe_words = [item for name in probe_names for item in parse_words(table_body(context['probe'], name), name)]
    baseline = record['p4_baseline']
    for name, row in suite_only.items():
        body = table_body(suite, name)
        if row['kind'] == 'words':
            assert set(row) == {'name', 'kind', 'words', 'data_words', 'suite_sha256'}, 'row keys: ' + name
            words = parse_words(body, name)
            assert row['words'] == len(words) and row['suite_sha256'] == words_digest(words), 'digest: ' + name
            assert row['data_words'] == sum(1 for _, ident in words if ident.startswith('data:')), 'data words: ' + name
            for word, ident in words:
                check_word(word, ident)
        elif row['kind'] == 'p4-rows':
            assert set(row) == {'name', 'kind', 'rows', 'suite_sha256'}, 'row keys: ' + name
            lines = p4_lines(body)
            assert row['rows'] == len(lines) and row['suite_sha256'] == sha256('\n'.join(lines).encode()), 'digest: ' + name
            if name == 'suite_timer_p4_cases':
                # the before/after link: the table renders to the pre-timer baseline lines, then the suite's own group line
                assert baseline['label'].startswith('regression evidence') and baseline['exit_code'] == 0 and \
                    baseline['group'] == 'p4-neighbours', 'baseline record'
                assert re.fullmatch(r'GROUP p4-neighbours pass checks=[1-9][0-9]*', baseline['lines'][-1]), 'baseline group line'
                assert lines == baseline['lines'][:-1], 'P4 table differs from the pre-timer baseline'
        else:
            assert row['kind'] == 'text' and set(row) == {'name', 'kind', 'suite_sha256'}, 'row keys: ' + name
            assert row['suite_sha256'] == sha256(strip_comments(body).encode()), 'digest: ' + name
    # the probe's guests (its copy of the drive guest, patched for the three-entry row, and its stopped-timer guest) must decode too
    for word, ident in probe_words:
        check_word(word, ident)
    # every expected value in the suite is either compared with the literals file or carries a derivation
    stats = check_expected_rows(suite, entries)
    # the model table uses the integers and never the Core identifier
    assert re.search(r'divisor\[3\]\s*=\s*\{16U,\s*64U,\s*256U\}', suite), 'model table does not use the integers 16, 64 and 256'
    assert 'tmu_ticks' not in suite and 'tmu_ticks' not in consumer, 'model table names the Core time-model identifier'
    model = record['time_model']
    assert model == {'divisors': [16, 64, 256], 'tpsc': [0, 1, 2], 'period': 'TCOR + 1 ticks', 'anchor': 'store index + 1',
                     'kind': 'S', 'cycle_accurate': False}, 'time model record'
    assert entries['div-4-16-64']['kind'] == 'S' and entries['div-4-16-64']['value'] == {'tpsc0': 16, 'tpsc1': 64, 'tpsc2': 256}, 'time model literal'
    # the eight control reasons: the suite's expected reasons equal this record and are pairwise distinct
    controls = record['controls']
    assert [item['name'] for item in controls] == re.findall(r'"([a-z-]+)"', re.search(r'control_names\[8\]\s*=\s*\{(.*?)\};', suite, re.S).group(1)), \
        'control names'
    reasons = [item['reason'] for item in controls]
    assert len(reasons) == 8 and len(set(reasons)) == 8, 'control reasons are not pairwise distinct'
    suite_reasons = re.findall(r'"((?:[^"\\]|\\.)*)"', table_body(suite, 'suite_timer_control_reasons'))
    assert suite_reasons == reasons, 'control reasons differ from the suite'
    # rights, independence, simplifications, tiers
    assert record['rights_status'] == RIGHTS, 'rights changed'
    assert record['independence_limit'] == literals['independence_limit'] and 'not an independent oracle' in record['independence_limit'], 'independence limit'
    assert record['expected_source'].startswith('Manual-cited literals') and 'emulator output' in record['expected_source'], 'expected source'
    assert record['reference'] == 'Renesas SH7750/SH7750S/SH7750R Group Hardware Manual R01UH0456EJ0702 Rev. 7.02', 'reference'
    simplifications = record['declared_simplifications']
    assert [item['id'] for item in simplifications] == ['tcr-unsupported-bits', 'tstr-unsupported-bits', 'p4-width-mask',
                                                       'unf-write-one-noop', 'running-writes', 'response-latency'], 'simplification inventory'
    for item in simplifications:
        entry = entries[item['id']]
        assert entry['kind'] == 'S', 'declared simplification must be kind S: ' + item['id']
        assert item['stop'] == entry.get('stop') and item['token'] == entry.get('token'), 'simplification stop/token: ' + item['id']
    tiers = record['tiers']
    assert tiers == {'portable': sorted(PORTABLE_SUITES), 'local-toolchain': sorted(LOCAL_SUITES)}, 'tiers'
    required = context['required']
    assert all(name in required for name in PORTABLE_SUITES + LOCAL_SUITES), 'new suite missing from the required inventory'
    assert sha256(canonical(record)) == REVIEWED_PIN, 'reviewed timer fixture policy changed'
    return stats


def load_context(root=ROOT):
    fixtures = root / 'tests/fixtures/sh4'
    literals_bytes = bounded(fixtures / 'timer_literals.json', 262144)
    return {
        'literals_bytes': literals_bytes, 'literals': strict_json(literals_bytes),
        'system': strict_json(bounded(fixtures / 'system_literals.json', 262144)),
        'suite': bounded(root / 'tests/test_timer_state.c', 1048576).decode('utf-8'),
        'consumer': bounded(root / 'tests/consumer/timer.c', 524288).decode('utf-8'),
        'probe': bounded(root / 'tests/test_timer_probe.c', 262144).decode('utf-8'),
        'required': strict_json(bounded(root / 'tests/required-suites.json', 65536))['required'],
    }


def resync(record, context, literals):
    """Replace the parsed literals and keep the recorded digest consistent, so a control isolates one check."""
    data = (json.dumps(literals, indent=1) + '\n').encode()
    context['literals_bytes'] = data
    context['literals'] = literals
    record['sources']['literals']['sha256'] = sha256(data)


def expect_rejected(name, fragment, record, context):
    try:
        admit(record, context)
    except AssertionError as error:
        assert fragment in str(error), 'control %s rejected for the wrong reason: %s' % (name, error)
        print('CONTROL %s rejected: %s' % (name, str(error)[:96]))
        return 1
    raise RuntimeError('Admission accepted incorrect ' + name)


def provenance():
    context = load_context()
    record_bytes = bounded(FIXTURES / 'timer.json', 1048576)
    record = strict_json(record_bytes)
    stats = admit(record, context)
    print('ADMITTED timer fixture: %d shared arrays, %d suite-only tables, %d literals, %d P4 baseline lines' % (
        len(record['sources']['shared_arrays']), len(record['sources']['suite_only']),
        len(context['literals']['literals']), len(record['p4_baseline']['lines'])))
    print('EXPECTED rows: %d tables, %d rows compared with a literal, %d rows with a derivation' % (
        stats['tables'], stats['linked'], stats['derived']))

    controls = 0

    def fresh():
        return copy.deepcopy(record), {key: copy.deepcopy(value) for key, value in context.items()}

    rec, ctx = fresh()
    rec['sources']['shared_arrays'][0]['suite_sha256'] = '0' * 64
    controls += expect_rejected('digest', 'digest: ', rec, ctx)
    rec, ctx = fresh()
    rec['sources']['shared_arrays'].pop()
    controls += expect_rejected('missing-case', 'shared array inventory', rec, ctx)
    rec, ctx = fresh()
    assert 'UINT16_C(0xD815)' in ctx['consumer']
    ctx['consumer'] = ctx['consumer'].replace('UINT16_C(0xD815)', 'UINT16_C(0xD816)', 1)
    controls += expect_rejected('consumer-copy-divergence', 'consumer-copy divergence', rec, ctx)
    rec, ctx = fresh()
    rec['rights_status']['redistribution'] = 'authorized'
    controls += expect_rejected('rights-authorized', 'rights changed', rec, ctx)
    rec, ctx = fresh()
    literals = copy.deepcopy(ctx['literals'])
    [e for e in literals['literals'] if e['id'] == 'tuni0-code-vector'][0]['value']['intevt'] = '0x401'
    resync(rec, ctx, literals)
    controls += expect_rejected('wrong-expected-literal', 'differs from literal', rec, ctx)
    rec, ctx = fresh()
    literals = copy.deepcopy(ctx['literals'])
    del [e for e in literals['literals'] if e['id'] == 'tstr-bits'][0]['source']
    resync(rec, ctx, literals)
    controls += expect_rejected('missing-citation', 'missing citation', rec, ctx)
    text = record_bytes.decode('utf-8')
    duplicated = text.replace('"schema": 1,', '"schema": 1,\n "schema": 1,', 1).encode()
    assert duplicated != record_bytes
    try:
        strict_json(duplicated)
    except AssertionError as error:
        assert 'duplicate JSON key' in str(error)
        print('CONTROL duplicate-json-key rejected: ' + str(error))
        controls += 1
    else:
        raise RuntimeError('Admission accepted incorrect duplicate-json-key')
    rec, ctx = fresh()
    literals = copy.deepcopy(ctx['literals'])
    del literals['red_run']
    resync(rec, ctx, literals)
    controls += expect_rejected('removed-red-run', 'literals keys', rec, ctx)
    rec, ctx = fresh()
    for key in ('suite', 'consumer'):
        assert 'UINT16_C(0x482E), /* ldc-vbr |' in ctx[key]
        ctx[key] = ctx[key].replace('UINT16_C(0x482E), /* ldc-vbr |', 'UINT16_C(0x482E), /* rte |', 1)
    controls += expect_rejected('word-names-wrong-family', 'is not rte', rec, ctx)
    rec, ctx = fresh()
    row = '{"intevt", 1U, UINT32_C(0x00000400)}, /* tuni0-code-vector */'
    assert ctx['suite'].count(row) >= 1
    ctx['suite'] = ctx['suite'].replace(row, row.replace(' /* tuni0-code-vector */', ''), 1)
    controls += expect_rejected('unlinked-expected-row', 'neither a literal id nor a derived: tag', rec, ctx)
    rec, ctx = fresh()
    rec['p4_baseline']['lines'][0] = rec['p4_baseline']['lines'][0].replace('LOAD_FAULT', 'STORE_FAULT')
    controls += expect_rejected('changed-baseline-line', 'differs from the pre-timer baseline', rec, ctx)
    rec, ctx = fresh()
    rec['controls'][1]['reason'] = rec['controls'][0]['reason']
    controls += expect_rejected('duplicated-control-reason', 'not pairwise distinct', rec, ctx)
    rec, ctx = fresh()
    assert '{16U, 64U, 256U}' in ctx['suite']
    ctx['suite'] = ctx['suite'].replace('{16U, 64U, 256U}', '{tmu_ticks[0], tmu_ticks[1], tmu_ticks[2]}', 1)
    controls += expect_rejected('core-identifier-in-model-table', 'model table does not use the integers', rec, ctx)
    assert controls == EXPECTED_CONTROLS, 'ran %d mutation controls, expected %d' % (controls, EXPECTED_CONTROLS)
    shared = sum(1 for _ in record['sources']['shared_arrays'])
    print('PASS: timer_provenance literals=%d arrays=%d expected-rows=%d controls=%d/%d rejected' % (
        len(context['literals']['literals']), shared + sum(1 for r in record['sources']['suite_only'] if r['kind'] == 'words'),
        stats['linked'] + stats['derived'], controls, EXPECTED_CONTROLS))


# ---- mutation lane (portable): needs only a C compiler -----------------------------------------
def absolute(path):
    path = Path(path)
    return path if path.is_absolute() else (ROOT / path)


def read_text(path, maximum):
    return bounded(path, maximum).decode('utf-8')


def compile_and_run(artifact, cc, includes, directory, args):
    """Compiles tests/test_timer_state.c and every Core source file of a scratch tree; returns (compile result, run result)."""
    binary = directory / 'suite'
    command = [cc] + CC_FLAGS + ['-I' + str(includes[0]), '-I' + str(includes[1]), str(directory / 'tests/test_timer_state.c'),
                                 *[str(path) for path in sorted((directory / 'src').glob('*.c'))], '-o', str(binary)]
    built = artifact.execute(command, timeout=CHILD_TIMEOUT)
    if built.returncode != 0:
        return built, None
    return built, artifact.execute([binary] + args, timeout=CHILD_TIMEOUT)


def make_tree(parent, core_text, suite_text, probe_text):
    tree = Path(tempfile.mkdtemp(prefix='mutant-', dir=parent))
    (tree / 'src').mkdir()
    (tree / 'tests').mkdir()
    for name, text in core_text.items():
        (tree / 'src' / name).write_text(text, encoding='utf-8')
    (tree / 'src/db_internal.h').write_text(read_text(ROOT / 'src/db_internal.h', 65536), encoding='utf-8')
    (tree / 'tests/test_timer_state.c').write_text(suite_text, encoding='utf-8')
    (tree / 'tests/test_timer_probe.c').write_text(probe_text, encoding='utf-8')
    return tree


def apply_mutation(core, old, new):
    """core maps each Core source file name to its text; the anchor must match exactly once across all files."""
    assert new != old, 'mutation does not change the text'
    count = sum(text.count(old) for text in core.values())
    assert count == 1, 'mutation anchor matches %d times, not exactly once' % count
    return {name: text.replace(old, new) for name, text in core.items()}


def run_mutant(artifact, cc, includes, parent, core, suite, probe, mutation):
    ident, old, new, group = mutation
    mutated = apply_mutation(core, old, new)
    tree = make_tree(parent, mutated, suite, probe)
    built, ran = compile_and_run(artifact, cc, includes, tree, ['--group', group])
    assert built.returncode == 0, 'lane error: mutant %s did not compile: %s' % (ident, built.stderr[-300:])
    first = ran.stderr.splitlines()[0] if ran.stderr.splitlines() else ''
    if ran.returncode == 0:
        return 'survived', ''
    assert ran.returncode == 1 and first.startswith('FAIL group=' + group), \
        'lane error: mutant %s ended with exit %d and "%s" instead of a failure in group %s' % (ident, ran.returncode, first[:80], group)
    # The suite prints __FILE__, which is absolute inside the scratch tree; keep only the part that names the repository file.
    return 'killed', first.replace(str(tree) + '/', '')


def observer_refusal(core):
    text = '\n'.join(core[name] for name in sorted(core))
    start = text.index('db_status db_read_memory(')
    end = text.index('\n}\n', start)
    region = text[start:end]
    assert region.count(REFUSAL_LINE) == 1 and text.count(REFUSAL_LINE) == 1, \
        'the explicit system-memory refusal is not present exactly once in db_read_memory'


def mutation_lane(args):
    artifact = module('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
    cc = str(args.cc)
    includes = (absolute(args.include), absolute(args.generated))
    core = {Path(item).name: read_text(absolute(item), 262144) for item in args.core}
    suite = read_text(absolute(args.suite), 1048576)
    probe = read_text(absolute(args.probe), 262144)
    with tempfile.TemporaryDirectory(prefix='dreamblast-timer-lane-') as scratch:
        parent = Path(scratch)
        # baseline control: the unmutated copy compiles and passes the whole suite, so a broken environment cannot look like kills
        tree = make_tree(parent, core, suite, probe)
        built, ran = compile_and_run(artifact, cc, includes, tree, [])
        assert built.returncode == 0, 'baseline did not compile: ' + built.stderr[-400:]
        assert ran.returncode == 0 and 'PASS: timer_state' in ran.stdout, 'baseline suite failed: ' + ran.stderr[-400:]
        print('BASELINE unmutated copy passes the whole suite')
        # the explicit observer refusal is present exactly once
        observer_refusal(core)
        # the ten mutants, four at a time; a survivor, a compile failure or a wrong killer fails the lane
        assert len(MUTATIONS) == EXPECTED_MUTANTS
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            outcomes = list(pool.map(lambda item: run_mutant(artifact, cc, includes, parent, core, suite, probe, item), MUTATIONS))
        killed = sum(1 for outcome, _ in outcomes if outcome == 'killed')
        for item, (outcome, first) in zip(MUTATIONS, outcomes):
            assert str(parent) not in first, 'lane error: the first failing line of %s still names the scratch tree' % item[0]
            print('MUTANT %s %s by group %s' % (item[0], outcome, item[3]))
            print('FIRST-FAILURE %s %s' % (item[0], first))
        assert killed == EXPECTED_MUTANTS, 'survivors: ' + ', '.join(item[0] for item, (outcome, _) in zip(MUTATIONS, outcomes) if outcome != 'killed')
        # the observer-flip control is expected to survive: the explicit refusal makes the flipped literal harmless
        flipped = apply_mutation(core, FLIP_ANCHOR, FLIP_NEW)
        flip_tree = make_tree(parent, flipped, suite, probe)
        probe_binary = flip_tree / 'probe'
        built = artifact.execute([cc] + CC_FLAGS + ['-I' + str(includes[0]), '-I' + str(includes[1]),
                                                   str(flip_tree / 'tests/test_timer_probe.c'), '-o', str(probe_binary)], timeout=CHILD_TIMEOUT)
        assert built.returncode == 0, 'flip control did not compile: ' + built.stderr[-300:]
        ran = artifact.execute([probe_binary, '--group', 'observer'], timeout=CHILD_TIMEOUT)
        assert ran.returncode == 0 and 'OBSERVER refused=48 canary=intact' in ran.stdout.splitlines(), \
            'observer flip did not survive: exit %d' % ran.returncode
        print('FLIP observer literal changed, the explicit refusal keeps every address refused (survives by design)')
        # lane self-controls, counted: each is rejected for its own reason
        selfs = 0
        for label, fragment, action in (
                ('zero-matches', 'matches 0 times', lambda: apply_mutation(core, 'no such anchor in the core', 'x')),
                ('two-matches', 'matches 2 times', lambda: apply_mutation(core, 'tmu_extra_level(machine, 1)', 'tmu_extra_level(machine, 1) /* twice */')),
                ('unchanged', 'does not change the text', lambda: apply_mutation(core, 'machine->tmu_tcnt = machine->tmu_tcor;', 'machine->tmu_tcnt = machine->tmu_tcor;')),
                ('refusal-removed', 'not present exactly once', lambda: observer_refusal({name: text.replace(REFUSAL_LINE, '/* removed */', 1) for name, text in core.items()}))):
            try:
                action()
            except AssertionError as error:
                assert fragment in str(error), 'self-control %s rejected for the wrong reason: %s' % (label, error)
                print('SELF-CONTROL %s rejected: %s' % (label, str(error)[:80]))
                selfs += 1
            else:
                raise RuntimeError('Lane accepted incorrect ' + label)
        comment = ('comment-only', '/* Starts counting from anchor with TCNT as stored; saturates and disarms past UINT64_MAX. */',
                   '/* Starts counting from the anchor with TCNT as stored; saturates and disarms past UINT64_MAX. */', 'tracer')
        assert run_mutant(artifact, cc, includes, parent, core, suite, probe, comment)[0] == 'survived', 'a comment-only edit must be reported as survived'
        print('SELF-CONTROL comment-only reported as survived')
        selfs += 1
        assert selfs == EXPECTED_SELF_CONTROLS, 'ran %d self-controls, expected %d' % (selfs, EXPECTED_SELF_CONTROLS)
    print('PASS: timer_mutation_lane baseline=pass killed=%d/%d self-controls=%d/%d observer-refusal=present-once observer-flip=survived' % (
        killed, EXPECTED_MUTANTS, selfs, EXPECTED_SELF_CONTROLS))


# ---- cross-assembly (local tier) -----------------------------------------------------------
def disassemble(output):
    words = []
    for line in output.splitlines():
        found = re.fullmatch(r'\s*[0-9a-f]+:\t([0-9a-f]{2}) ([0-9a-f]{2})\s*\t(\S+)\s*(.*)', line)
        if found:
            words.append((int(found.group(2), 16) << 8) | int(found.group(1), 16))
    return words


def guest_texts(source, extra=()):
    """name -> [(word, id, asm text)] for every case_timer_*_words and suite_timer_*_words array, and the named extra arrays."""
    guests = {}
    for name in table_names(source, 'case_timer_') + [n for n in table_names(source, 'suite_timer_') if n.endswith('_words')] + list(extra):
        body = table_body(source, name)
        items = re.findall(r'UINT16_C\(0x([0-9A-Fa-f]{4})\)\s*,?\s*/\*\s*(.*?)\s*\|\s*(.*?)\s*\*/', body)
        assert len(items) == len(re.findall(r'UINT16_C\(', body)), 'word without an id | text comment: ' + name
        guests[name] = [(int(word, 16), ident, text) for word, ident, text in items]
    return guests


def require_tools(prefix):
    for name in ('sh-elf-as', 'sh-elf-objdump'):
        assert (prefix / name).is_file(), 'cross-assembly tool missing (a missing tool is a failure, never a skip): ' + name


def compare(expected, observed, name):
    assert len(observed) == len(expected), 'cross-assembly word count of %s: %d != %d' % (name, len(observed), len(expected))
    for index, (want, got) in enumerate(zip(expected, observed)):
        assert want == got, 'cross-assembly mismatch in %s at %d: expected %04X, assembler gave %04X' % (name, index, want, got)


def crosscheck(toolchain):
    artifact = module('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
    prefix = Path(toolchain) / 'prefix/bin'
    assembler, objdump = prefix / 'sh-elf-as', prefix / 'sh-elf-objdump'
    require_tools(prefix)
    suite = read_text(ROOT / 'tests/test_timer_state.c', 1048576)
    probe = read_text(ROOT / 'tests/test_timer_probe.c', 262144)
    guests = guest_texts(suite)
    probe_guests = guest_texts(probe, [n for n in table_names(probe, 'probe_timer_') if n.endswith('_words')])
    assert sorted(probe_guests) == ['probe_timer_period_words', 'probe_timer_stopped_words'], 'probe guest inventory'
    guests.update(probe_guests)
    assert 'case_timer_tracer_words' in guests and len(guests) >= 10, 'guest inventory'
    total = 0
    observed_by_name = {}
    with tempfile.TemporaryDirectory(prefix='dreamblast-timer-xs-') as temporary:
        for name, items in guests.items():
            source, obj = Path(temporary) / (name + '.s'), Path(temporary) / (name + '.o')
            lines = []
            for word, ident, text in items:
                lines.append(' %s\n' % text)
            source.write_text(' .text\n' + ''.join(lines))
            result = artifact.execute([assembler, '-isa=sh4', '-little', '-o', obj, source], timeout=30)
            assert result.returncode == 0, 'sh-elf-as failed on %s: %s' % (name, result.stderr[-400:])
            result = artifact.execute([objdump, '-d', '-z', obj], timeout=30)
            assert result.returncode == 0, 'sh-elf-objdump failed on %s: %s' % (name, result.stdout[-100:] + result.stderr[-400:])
            observed = disassemble(result.stdout)
            compare([word for word, _, _ in items], observed, name)
            observed_by_name[name] = observed
            total += len(items)
        # controls: a wrong word and a missing tool are rejected, never passed
        name = 'case_timer_tracer_words'
        changed = [word for word, _, _ in guests[name]]
        changed[0] ^= 0x0100
        try:
            compare(changed, observed_by_name[name], name)
        except AssertionError as error:
            print('CONTROL wrong-word rejected: ' + str(error)[:80])
        else:
            raise RuntimeError('Cross-check accepted a wrong word')
        try:
            require_tools(Path(temporary) / 'absent/prefix/bin')
        except AssertionError as error:
            print('CONTROL missing-tool rejected: ' + str(error)[:96])
        else:
            raise RuntimeError('Cross-check accepted a missing tool')
    print('PASS: timer_encoding_crosscheck %d guests (%d words) assembled by sh-elf-as equal the committed arrays' % (len(guests), total))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('mutation', 'provenance', 'crosscheck'), required=True)
    parser.add_argument('--toolchain', type=Path)
    parser.add_argument('--cc')
    parser.add_argument('--include')
    parser.add_argument('--generated')
    parser.add_argument('--suite')
    parser.add_argument('--probe')
    parser.add_argument('--core', nargs='+')
    parsed = parser.parse_args()
    if parsed.group == 'provenance':
        provenance()
    elif parsed.group == 'mutation':
        for option in ('cc', 'include', 'generated', 'suite', 'probe', 'core'):
            assert getattr(parsed, option) is not None, '--%s is required for the mutation group' % option
        mutation_lane(parsed)
    else:
        assert parsed.toolchain is not None, '--toolchain DIR is required for the crosscheck group'
        crosscheck(parsed.toolchain)
