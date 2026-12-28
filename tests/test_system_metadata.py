"""Admit the Phase 12 system-state evidence (stdlib only, run as python3 -I with asserts on).

Group provenance (portable): the word arrays in tests/test_system_state.c and the installed
consumer, the suite-only tables, the literal table and the pre-Phase-12 P4 baseline agree with
tests/fixtures/sh4/system.json; every mutation control is rejected.
Group crosscheck (local tier): sh-elf-as words equal the literal table; a missing tool fails.
Semantic truth stays in the C suite; this file only admits what the suite and consumer execute."""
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
FIXTURES = ROOT / 'tests/fixtures/sh4'
# Pin update (earlier value 09bc4d61...8236): the SSR-load literal moved from a model choice to the manual operation
# lines (SH-4 Software Manual section 9.50), which changes the literals digest and two suite table digests.
REVIEWED_PIN = '1cde17096acc3b0f49a4313ea52904e7cf4886834347fa8555fdd43da5b720d8'
NEW_SUITES_PORTABLE = ('dormant_equivalence', 'system_state', 'system_state_probe', 'system_provenance')
NEW_SUITES_LOCAL = ('dormant_equivalence_compiled', 'system_encoding_crosscheck')
EXPECTED_CONTROLS = 11  # counted mutation controls of the provenance group; removing one must change this number
RIGHTS = {'code': 'original-local-authorized', 'assets': 'none', 'generated_binary': 'original-local-authorized',
          'redistribution': 'not-authorized-pending-owner-decision'}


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
    return [(int(word, 16), ident) for word, ident in items]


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


def check_expected_rows(suite, entries):
    """Total gate over every tracer_field table of the suite (a table that is not gated, or a row that
    is not parsed, fails). A row carries either a literal id whose hex value equals the expected value,
    or a 'derived:' tag with its one-line derivation; a row with neither fails. Ids after 'derived:'
    are prose and are not compared."""
    declared = sorted(re.findall(r'static const tracer_field (\w+)\[\]\s*=', suite))
    assert declared == sorted(name for name in table_names(suite, 'suite_system_') if name.endswith('_expected')), \
        'expected-table inventory'
    assert len(declared) >= 4, 'expected-table inventory is too small'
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
                if entry is not None and isinstance(entry.get('value'), str) and entry['value'].startswith('0x'):
                    assert int(entry['value'], 16) == int(value, 16), 'expected %s differs from literal %s' % (field, token)
                    compared += 1
            if compared:
                linked += 1
            else:
                assert len(note.strip()) >= 12, 'expected row %s.%s has neither a literal id nor a derived: tag' % (table, field)
                derived += 1
    return {'tables': len(declared), 'linked': linked, 'derived': derived}


def family_matches(family, word):
    """A neighbour_exclusions family such as 0x6nm0 or 0xC8ii: each nibble is fixed or free (n, m, i)."""
    assert re.fullmatch(r'0x[0-9A-Fa-fnmi]{4}', family), 'family form: ' + family
    mask = match = 0
    for index, char in enumerate(family[2:]):
        if char not in 'nmi':
            mask |= 0xF << (12 - 4 * index)
            match |= int(char, 16) << (12 - 4 * index)
    return (word & mask) == match


def admit(record, context):
    literals, baseline = context['literals'], context['baseline']
    suite, consumer = context['suite'], context['consumer']
    # structure
    assert set(record) == {'schema', 'fixture_id', 'profile', 'sources', 'decode_table', 'recipe', 'expected_source',
                           'reference', 'rights_status', 'independence_limit', 'declared_simplifications', 'tiers'}, 'key inventory'
    assert record['schema'] == 1 and record['fixture_id'] == 'dreamblast-sh4-system-v1'
    assert record['profile'] == 'dreamcast-direct-load-scene'
    assert record['recipe'] == {'command': 'sh scripts/check.sh', 'cross_toolchain': 'local tier only: sh-elf-as and sh-elf-objdump from the admitted Phase 9 toolchain (ctest system_encoding_crosscheck)'}
    # sources and literal table
    sources = record['sources']
    assert set(sources) == {'literals', 'p4_baseline', 'shared_arrays', 'suite_only'}, 'sources inventory'
    assert sources['literals'] == {'path': 'tests/fixtures/sh4/system_literals.json', 'sha256': sha256(context['literals_bytes'])}, 'literals digest'
    assert sources['p4_baseline'] == {'path': 'tests/fixtures/sh4/system_p4_baseline.json', 'sha256': sha256(context['baseline_bytes'])}, 'baseline digest'
    assert literals['schema'] == 1 and set(literals) == {'schema', 'sources', 'kinds', 'literals', 'neighbour_exclusions', 'independence_limit', 'red_run'}, 'literals keys'
    assert isinstance(literals.get('red_run'), dict) and literals['red_run']['stop'] == 'DB_STOP_UNSUPPORTED_OPCODE' and \
        literals['red_run']['exit_code'] == 1, 'red_run missing or wrong'
    entries = {}
    for entry in literals['literals']:
        assert entry['id'] not in entries, 'duplicate literal id'
        entries[entry['id']] = entry
        assert entry['kind'] in ('M', 'S', 'D'), 'literal kind: ' + entry['id']
        source = entry.get('source')
        # The non-authoritative mirror (ADCS 7182230F) is cited by page only; every other source needs a section too.
        needed = ('document', 'page') if isinstance(source, dict) and source.get('document') == 'ADCS 7182230F' else ('document', 'section', 'page')
        assert isinstance(source, dict) and all(isinstance(source.get(key), str) and source[key] for key in needed), \
            'missing citation: ' + entry['id']
        if 'mask' in entry:
            assert re.fullmatch(r'[0-9A-F]{4}', entry['mask']) and re.fullmatch(r'[0-9A-F]{4}', entry['match']), 'mask: ' + entry['id']
            assert int(entry['match'], 16) & ~int(entry['mask'], 16) == 0, 'match outside mask: ' + entry['id']
    assert 'manual reset transition not modelled' in entries['trapa-bl1-refused']['fact'], 'TRAPA BL=1 phrase'
    # decode table
    assert set(record['decode_table']) == {'system_rows', 'core_subset'} and \
        record['decode_table']['system_rows'] == 'mask and match of each literals-file entry that has them', 'decode table keys'
    core = {}
    for row in record['decode_table']['core_subset']:
        assert set(row) == {'name', 'mask', 'match', 'profiles', 'citation'}, 'core row keys'
        assert row['name'].startswith('core:') and row['name'] not in core
        core[row['name']] = (int(row['mask'], 16), int(row['match'], 16))
        assert row['citation'].startswith('f7c0729 src/dreamblast.c db_run decode chain'), 'core citation'
    # shared word arrays: suite and consumer copies must be identical and pinned
    suite_shared = table_names(suite, 'case_system_')
    consumer_shared = table_names(consumer, 'case_system_')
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
            if ident.startswith('data:'):
                continue
            if ident.startswith('core:'):
                assert ident in core, 'unknown core id: ' + ident
                mask, match = core[ident]
                assert (word & mask) == match, 'word %04X is not %s' % (word, ident)
            else:
                entry = entries.get(ident)
                assert entry is not None and 'mask' in entry, 'unknown literal id: ' + ident
                assert (word & int(entry['mask'], 16)) == int(entry['match'], 16), 'word %04X is not %s' % (word, ident)
    # suite-only tables (digest only), plus the id-checked families
    suite_only = {row['name']: row for row in sources['suite_only']}
    assert len(suite_only) == len(sources['suite_only']), 'duplicate suite-only table'
    assert sorted(suite_only) == table_names(suite, 'suite_system_'), 'suite-only inventory'
    assert not table_names(consumer, 'suite_system_'), 'suite-only table leaked into the consumer'
    for name, row in suite_only.items():
        body = table_body(suite, name)
        if row['kind'] == 'words':
            assert set(row) == {'name', 'kind', 'words', 'suite_sha256'}, 'row keys: ' + name
            words = parse_words(body, name)
            assert row['words'] == len(words) and row['suite_sha256'] == words_digest(words), 'digest: ' + name
            if name == 'suite_system_neighbour_words':
                for word, ident in words:
                    entry = entries.get(ident)
                    assert entry is not None and entry['kind'] == 'D' and ident.startswith('nb-') and 'mask' in entry, 'not a kind-D neighbour: ' + ident
                    assert (word & int(entry['mask'], 16)) == int(entry['match'], 16), 'neighbour %04X is not %s' % (word, ident)
                assert {ident for _, ident in words} == {i for i, e in entries.items() if i.startswith('nb-') and 'mask' in e}, 'neighbour coverage'
            elif name == 'suite_system_sgr_load_words':
                assert {ident for _, ident in words} == {'ldc-sgr', 'ldc-l-sgr'}, 'SGR load coverage'
                for word, ident in words:
                    assert (word & int(entries[ident]['mask'], 16)) == int(entries[ident]['match'], 16), 'SGR load word'
            elif name == 'suite_system_exclusion_words':
                families = [item['family'] for item in literals['neighbour_exclusions']]
                assert [ident for _, ident in words] == families, 'exclusion family order'
                for word, ident in words:
                    assert family_matches(ident, word), 'exclusion %04X is not %s' % (word, ident)
        elif row['kind'] == 'p4-rows':
            assert set(row) == {'name', 'kind', 'rows', 'suite_sha256'}, 'row keys: ' + name
            lines = p4_lines(body)
            assert row['rows'] == len(lines) and row['suite_sha256'] == sha256('\n'.join(lines).encode()), 'digest: ' + name
            # the before/after link: the table renders to the pre-Phase-12 baseline lines
            assert baseline['label'].startswith('regression evidence') and baseline['exit_code'] == 0 and baseline['group'] == 'p4-neighbours', 'baseline record'
            assert lines == baseline['lines'], 'P4 table differs from the pre-Phase-12 baseline'
        else:
            assert row['kind'] == 'text' and set(row) == {'name', 'kind', 'suite_sha256'}, 'row keys: ' + name
            assert row['suite_sha256'] == sha256(strip_comments(body).encode()), 'digest: ' + name
    # every expected value in the suite is either compared with the literals file or carries a derivation
    stats = check_expected_rows(suite, entries)
    # rights, independence, simplifications, tiers
    assert record['rights_status'] == RIGHTS, 'rights changed'
    assert record['independence_limit'] == literals['independence_limit'] and 'not an independent oracle' in record['independence_limit'], 'independence limit'
    assert record['expected_source'].startswith('Manual-cited literals') and 'emulator output' in record['expected_source'], 'expected source'
    assert record['reference'] == 'Renesas SH7750/SH7750S/SH7750R Group Hardware Manual R01UH0456EJ0702 Rev. 7.02', 'reference'
    simplifications = record['declared_simplifications']
    assert [item['id'] for item in simplifications] == ['initial-sr', 'p4-stored-as-written', 'ldc-sr-md0-refused',
                                                       'rte-ssr-md0-refused', 'trapa-bl1-refused', 'slot-illegal-not-converted'], 'simplification inventory'
    for item in simplifications:
        entry = entries[item['id']]
        assert entry['kind'] == 'S', 'declared simplification must be kind S: ' + item['id']
        assert item['stop'] == entry.get('stop') and item['token'] == entry.get('token'), 'simplification stop/token: ' + item['id']
    assert 'manual reset transition not modelled' in [item for item in simplifications if item['id'] == 'trapa-bl1-refused'][0]['phrase']
    tiers = record['tiers']
    assert tiers == {'portable': sorted(NEW_SUITES_PORTABLE), 'local-toolchain': sorted(NEW_SUITES_LOCAL)}, 'tiers'
    required = context['required']
    assert all(name in required for name in NEW_SUITES_PORTABLE + NEW_SUITES_LOCAL), 'new suite missing from the required inventory'
    assert sha256(canonical(record)) == REVIEWED_PIN, 'reviewed system fixture policy changed'
    return stats


def load_context(root=ROOT):
    fixtures = root / 'tests/fixtures/sh4'
    literals_bytes = bounded(fixtures / 'system_literals.json', 262144)
    baseline_bytes = bounded(fixtures / 'system_p4_baseline.json', 65536)
    return {
        'literals_bytes': literals_bytes, 'literals': strict_json(literals_bytes),
        'baseline_bytes': baseline_bytes, 'baseline': strict_json(baseline_bytes),
        'suite': bounded(root / 'tests/test_system_state.c', 524288).decode('utf-8'),
        'consumer': bounded(root / 'tests/consumer/system.c', 524288).decode('utf-8'),
        'required': strict_json(bounded(root / 'tests/required-suites.json', 65536))['required'],
    }


def resync(record, context, key, obj):
    """Replace a parsed input and keep its recorded digest consistent, so a control isolates one check."""
    data = (json.dumps(obj, indent=1) + '\n').encode()
    context[key + '_bytes'] = data
    context[key] = obj
    record['sources']['literals' if key == 'literals' else 'p4_baseline']['sha256'] = sha256(data)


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
    record = strict_json(bounded(FIXTURES / 'system.json', 262144))
    stats = admit(record, context)
    print('ADMITTED system fixture: %d shared arrays, %d suite-only tables, %d literals, %d P4 baseline lines' % (
        len(record['sources']['shared_arrays']), len(record['sources']['suite_only']),
        len(context['literals']['literals']), len(context['baseline']['lines'])))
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
    ctx['consumer'] = ctx['consumer'].replace('UINT16_C(0xD80C)', 'UINT16_C(0xD80D)', 1)
    controls += expect_rejected('consumer-copy-divergence', 'consumer-copy divergence', rec, ctx)
    rec, ctx = fresh()
    rec['rights_status']['redistribution'] = 'authorized'
    controls += expect_rejected('rights-authorized', 'rights changed', rec, ctx)
    rec, ctx = fresh()
    literals = copy.deepcopy(ctx['literals'])
    [e for e in literals['literals'] if e['id'] == 'tracer-tra'][0]['value'] = '0x00000055'
    resync(rec, ctx, 'literals', literals)
    controls += expect_rejected('wrong-expected-literal', 'differs from literal', rec, ctx)
    rec, ctx = fresh()
    literals = copy.deepcopy(ctx['literals'])
    del [e for e in literals['literals'] if e['id'] == 'ldc-sr'][0]['source']
    resync(rec, ctx, 'literals', literals)
    controls += expect_rejected('missing-citation', 'missing citation', rec, ctx)
    text = context['literals_bytes'].decode('utf-8')
    duplicated = text.replace('"schema": 1,', '"schema": 1,\n "schema": 1,', 1).encode()
    assert duplicated != context['literals_bytes']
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
    resync(rec, ctx, 'literals', literals)
    controls += expect_rejected('removed-red-run', 'literals keys', rec, ctx)
    rec, ctx = fresh()
    for key in ('suite', 'consumer'):
        ctx[key] = ctx[key].replace('UINT16_C(0xC315), /* trapa */', 'UINT16_C(0xC315), /* rte */', 1)
    assert ctx['suite'] != context['suite']
    controls += expect_rejected('word-names-wrong-family', 'is not rte', rec, ctx)
    rec, ctx = fresh()
    row = '{"sentinel", 32U, UINT32_C(0xD0C0FFEE)}, /* tracer-sentinel */'
    assert ctx['suite'].count(row) == 1
    ctx['suite'] = ctx['suite'].replace(row, row.replace(' /* tracer-sentinel */', ''))
    controls += expect_rejected('unlinked-expected-row', 'neither a literal id nor a derived: tag', rec, ctx)
    rec, ctx = fresh()
    baseline = copy.deepcopy(ctx['baseline'])
    baseline['lines'][0] = baseline['lines'][0].replace('LOAD_FAULT', 'STORE_FAULT')
    resync(rec, ctx, 'baseline', baseline)
    controls += expect_rejected('changed-baseline-line', 'differs from the pre-Phase-12 baseline', rec, ctx)
    assert controls == EXPECTED_CONTROLS, 'ran %d mutation controls, expected %d' % (controls, EXPECTED_CONTROLS)
    print('PASS: system_provenance admitted the system fixture; %d mutation controls executed and rejected' % controls)


# ---- cross-assembly (local tier) -----------------------------------------------------------
def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


def expected_listing(literals):
    """(assembler line, expected word, mnemonic) per literal entry with xs true, in file order."""
    registers = {'m': 1, 'n': 2}
    rows = []
    for entry in literals['literals']:
        if entry.get('xs') is not True:
            continue
        pattern = entry['value']
        word_bits = ''
        index = 0
        while index < 16:
            char = pattern[index]
            if char in '01':
                word_bits += char
                index += 1
            elif char in 'mn':
                word_bits += format(registers[char], '04b')
                index += 4
            else:
                assert char == 'i' and pattern[index:index + 8] == 'iiiiiiii', pattern
                word_bits += format(0x15, '08b')
                index += 8
        assert len(word_bits) == 16, pattern
        text = entry['form'].split(' (')[0].replace('#imm', '#21').replace('Rm', 'r1').replace('Rn', 'r2').lower()
        words = [(int(word_bits, 2), text.split()[0])]
        if text == 'rte':
            words.append((0x0009, 'nop'))
        rows.append((text, words, entry['id']))
    return rows


def disassemble(output):
    words = []
    for line in output.splitlines():
        found = re.fullmatch(r'\s*[0-9a-f]+:\t([0-9a-f]{2}) ([0-9a-f]{2})\s*\t(\S+)\s*(.*)', line)
        if found:
            words.append(((int(found.group(2), 16) << 8) | int(found.group(1), 16), found.group(3)))
    return words


def compare(rows, observed):
    expected = [pair for _, words, _ in rows for pair in words]
    assert len(observed) == len(expected), 'cross-assembly word count %d != %d' % (len(observed), len(expected))
    for index, ((word, mnemonic), (got_word, got_mnemonic)) in enumerate(zip(expected, observed)):
        assert word == got_word and mnemonic == got_mnemonic, \
            'cross-assembly mismatch at %d: expected %04X %s, assembler gave %04X %s' % (index, word, mnemonic, got_word, got_mnemonic)


def require_tools(prefix):
    for name in ('sh-elf-as', 'sh-elf-objdump'):
        assert (prefix / name).is_file(), 'cross-assembly tool missing (a missing tool is a failure, never a skip): ' + name


def crosscheck(toolchain):
    artifact = module('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
    prefix = Path(toolchain) / 'prefix/bin'
    assembler, objdump = prefix / 'sh-elf-as', prefix / 'sh-elf-objdump'
    require_tools(prefix)
    literals = strict_json(bounded(FIXTURES / 'system_literals.json', 262144))
    rows = expected_listing(literals)
    ids = [row[2] for row in rows]
    assert 'rte' in ids and 'trapa' in ids and 'mov-l-postinc' in ids and 'stc-l-sgr' in ids and 'stc-sgr' in ids, 'listing coverage'
    assert 'ldc-sgr' not in ids and 'ldc-l-sgr' not in ids, 'SGR loads must be excluded (xs false)'
    with tempfile.TemporaryDirectory(prefix='dreamblast-system-xs-') as temporary:
        source, obj = Path(temporary) / 'system.s', Path(temporary) / 'system.o'
        source.write_text(' .text\n' + ''.join(' %s\n' % text + (' nop\n' if text == 'rte' else '') for text, _, _ in rows))
        result = artifact.execute([assembler, '-isa=sh4', '-little', '-o', obj, source], timeout=30)
        assert result.returncode == 0, 'sh-elf-as failed: ' + result.stderr[-400:]
        result = artifact.execute([objdump, '-d', obj], timeout=30)
        assert result.returncode == 0, 'sh-elf-objdump failed: ' + result.stderr[-400:]
    observed = disassemble(result.stdout)
    compare(rows, observed)
    # controls: a wrong literal and a missing tool are rejected, never passed
    changed = copy.deepcopy(rows)
    changed[0] = (changed[0][0], [(changed[0][1][0][0] ^ 0x0100, changed[0][1][0][1])], changed[0][2])
    try:
        compare(changed, observed)
    except AssertionError as error:
        print('CONTROL wrong-literal rejected: ' + str(error)[:80])
    else:
        raise RuntimeError('Cross-check accepted a wrong literal')
    try:
        require_tools(Path(temporary) / 'absent/prefix/bin')
    except AssertionError as error:
        print('CONTROL missing-tool rejected: ' + str(error)[:96])
    else:
        raise RuntimeError('Cross-check accepted a missing tool')
    print('PASS: system_encoding_crosscheck %d forms (%d words) assembled by sh-elf-as equal the literal table; the two SGR loads are excluded' % (len(rows), len(observed)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('provenance', 'crosscheck'), required=True)
    parser.add_argument('--toolchain', type=Path)
    args = parser.parse_args()
    if args.group == 'provenance':
        provenance()
    else:
        assert args.toolchain is not None, '--toolchain DIR is required for the crosscheck group'
        crosscheck(args.toolchain)
