"""Provenance and admission checks of the original single-precision C guest (stdlib only, run as python3 -I with asserts on).

Group provenance needs no toolchain: pinned hashes, literals recomputed from the independent model, the fixture oracle,
forbidden constructs in the source and counted controls that must each fail with a named reason.
Group admission admits a built manifest through the float guest tool; a missing manifest fails, it never skips."""
import argparse
import copy
import importlib.util
import json
from pathlib import Path
import re
import sys
import types

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('float_guest', ROOT / 'tools/float_guest.py')
fg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fg)
common = fg.common

# The operand search result as reviewed (written down from the first selection; the search is a pure function).
PINNED_SEARCH = {'div': (0x4114b925, 0x40e8d5c7), 'sqrt': (0x3fc29912,),
                 'fmac': (0x3fa1fb04, 0x3f8991f1, 0xbf99384d), 'contraction': (0x3fd53459, 0x3fcde795, 0xc030f1af),
                 'ftrc': (0xc57615fd,), 'fneg': (0x4000ead7,), 'fabs': (0xc12b11e5,), 'bits': (0x3fb4a5f3,),
                 'compare': (0x41074b9c, 0x407abf58)}


# Rules over the comment-stripped guest source (each has its own reason name and its own provenance control).
ALLOWED_FLOAT_LITERALS = ('0.0f', '1.0f')
ALLOWED_BUILTINS = ('__builtin_sqrtf', '__builtin_fabsf', '__builtin_fmaf')
ALLOWED_CALLS = ('if', 'for', 'while', 'do', 'volatile', 'sizeof', '__asm__', '__attribute__', 'section', 'guest_entry', 'WORD', 'FLOATWORD',
                 'HALF', 'SET_FPSCR', 'ROUND_TRIP', 'TILE', 'ROUNDED_FORMS', *ALLOWED_BUILTINS)
FLOAT_TOKEN = re.compile(r'(?<![\w.])(?:(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+)[fFlL]?(?![\w.])'
                         r'|(?<![\w.])0[xX][0-9a-fA-F]*\.?[0-9a-fA-F]*[pP][+-]?\d+[fFlL]?')


INTEGER_TOKEN = re.compile(r'(?<![\w.])(?:0[xX][0-9a-fA-F]+|\d+)[uUlL]*(?![\w.])')


def float_expressions(code):
    """The text of every expression whose operands are floats: the right side of a store into a float word, the initialiser of a
    float variable and the condition of an if that names one. An integer constant there would be converted (and may be folded)
    by the compiler, so every operand must be a volatile image read or one of the two allowed float literals."""
    names = re.findall(r'\bfloat\s+(\w+)', code)
    found = [m.group(1) for m in re.finditer(r'FLOATWORD\((?:[^()]|\([^()]*\))*\)\s*=\s*([^;]*);', code)]
    found += [m.group(1) for m in re.finditer(r'\bfloat\s+\w+\s*=\s*([^;]*);', code)]
    found += [m.group(1) for m in re.finditer(r'\bif\s*\(([^)]*)\)', code) if any(re.search(r'\b' + n + r'\b', m.group(1)) for n in names)]
    return found


def top_level_statements(code):
    """Statements at brace depth zero, after the preprocessor lines (with continuations) are removed."""
    code = re.sub(r'^[ \t]*#(?:[^\n\\]|\\\n|\\[^\n])*$', '', code, flags=re.M)
    statements, current, depth = [], '', 0
    for index, char in enumerate(code):
        current += char
        if char == '{':
            depth += 1
        elif char == '}':
            depth -= 1
            if depth == 0 and code[index + 1:].lstrip()[:1] != ';':
                statements.append(current.strip())
                current = ''
        elif char == ';' and depth == 0:
            statements.append(current.strip())
            current = ''
    return [s for s in statements if s]


def scan_source(code):
    """Refuses a guest source that could fold its operands or call a library; the reason names the rule."""
    if re.search(r'\bdouble\b', code):
        raise common.Refusal('source_rule: double')
    if re.search(r'#\s*include', code):
        raise common.Refusal('source_rule: include')
    for token in [m.group(0) for m in FLOAT_TOKEN.finditer(code)]:
        if token not in ALLOWED_FLOAT_LITERALS:
            raise common.Refusal('source_rule: float literal ' + token)
    for expression in float_expressions(code):
        bare = re.sub(r'op\[\d+\]', 'op', expression)
        for allowed in ALLOWED_FLOAT_LITERALS:
            bare = bare.replace(allowed, ' ')
        found = INTEGER_TOKEN.search(bare)
        if found is not None:
            raise common.Refusal('source_rule: integer constant in a float expression ' + found.group(0))
    for name in re.findall(r'__builtin_\w+', code):
        if name not in ALLOWED_BUILTINS:
            raise common.Refusal('source_rule: builtin ' + name)
    for name in re.findall(r'\b([A-Za-z_]\w*)\s*\(', code):
        if name not in ALLOWED_CALLS:
            raise common.Refusal('source_rule: library call ' + name)
    if not re.search(r'static const volatile u32 operands\[\d+\] = \{', code) or 'static const volatile u32 integer_operand = ' not in code:
        raise common.Refusal('source_rule: operand tables')
    for statement in top_level_statements(code):
        if not (statement.startswith('typedef ') or statement.startswith('static const volatile u32 ')
                or statement.startswith('__attribute__((section(".text.entry")')):
            raise common.Refusal('source_rule: static data ' + statement[:40])
    if len(re.findall(r'\bstatic\b', code)) != 2 or re.search(r'\bextern\b', code):
        raise common.Refusal('source_rule: static data')


def check_search(pinned, found):
    """Refuses an operand search result that differs from the pinned constants."""
    if found != pinned:
        raise common.Refusal('semantic_mismatch: operand search differs from the pinned constants')


def expect_refusal(label, reason, action):
    try:
        action()
    except common.Refusal as error:
        assert reason in str(error), label + ': wrong reason: ' + str(error)
        return 1
    raise AssertionError(label + ': was not rejected')


def stripped_source():
    text = fg.SOURCE.read_text()
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def consumer_literals(text):
    """Every literal of the independent consumer, parsed from its C text."""
    def define(name):
        match = re.search(r'#define ' + name + r' (?:UINT32_C\()?(0x[0-9a-fA-F]+|[0-9]+)U?\)?', text)
        if match is None:
            raise common.Refusal('consumer_literal: missing ' + name)
        return int(match.group(1), 0)

    def table(name):
        match = re.search(name + r'\[[A-Z_]+\]=\{([^}]*)\}', text)
        if match is None:
            raise common.Refusal('consumer_literal: missing table ' + name)
        return [int(v, 16) for v in re.findall(r'UINT(?:32|16)_C\((0x[0-9a-fA-F]+)\)', match.group(1))]
    other = re.search(r'if\(rounding\) expected\[0\]=UINT32_C\((0x[0-9a-fA-F]+)\)', text)
    if other is None:
        raise common.Refusal('consumer_literal: missing rounding alternative')
    return {'completion': define('COMPLETION'), 'completion_value': define('COMPLETION_VALUE'),
            'result_base': define('RESULT_BASE'), 'count': define('RESULT_COUNT'), 'bound': define('BOUND'), 'tile_size': define('TILE_SIZE'),
            'retired': define('EXPECTED_RETIRED'), 'status_loads': define('STATUS_LOADS'),
            'results': table('RESULTS'), 'tiles': table('TILES'), 'rounding_alternative': int(other.group(1), 16)}


def check_consumer(text, literal):
    """Refuses a consumer text whose literals differ from the model-derived literals file."""
    found = consumer_literals(text)
    oracle = literal['oracle']
    rows = sorted((int(entry['address'], 16), int(entry['bits'], 16))
                  for phase in oracle['results'] for entry in phase['results'].values())
    expected_results = [bits for _, bits in rows]
    first_zero_add = int(oracle['results'][1]['results']['add']['bits'], 16)
    wanted = {'completion': int(oracle['completion_address'], 16), 'completion_value': int(oracle['completion_value'], 16),
              'result_base': rows[0][0], 'count': len(rows), 'bound': oracle['max_retired'],
              'tile_size': oracle['tile_size'], 'results': expected_results,
              'retired': oracle['retired'], 'status_loads': oracle['rounding_phases'],
              'tiles': [int(t['rgb565'], 16) for t in oracle['tiles']],
              'rounding_alternative': first_zero_add}
    assert [address for address, _ in rows] == [fg.row_address(i) for i in range(len(rows))]
    for name, value in wanted.items():
        if found[name] != value:
            raise common.Refusal('consumer_literal: ' + name + ' differs from the model-derived literals')
    if len(found['results']) != len(fg.RESULT_TABLE) or len(found['tiles']) != 4:
        raise common.Refusal('consumer_literal: table size')


def check_fixture_data(data):
    """Runs the real fixture validator on edited fixture data (the file read is replaced for this call only)."""
    original = common.strict
    common.strict = lambda path: data if path == fg.FIXTURE else original(path)
    try:
        return fg.fixture()
    finally:
        common.strict = original


def check_literals(text):
    """Refuses a literals text that differs from the model output."""
    if text != fg.literals_text():
        raise common.Refusal('semantic_mismatch: literals differ from the model')


def operand_properties():
    """Unconditional operand assertions (not counted controls): rounding sensitive forms differ between the two modes, the
    fused and unfused forms differ from each other in both modes, nothing is NaN, infinity or denormal and every flush variant
    of the model agrees."""
    model = fg.model
    chosen = fg.select_operands()
    every = [word for words in chosen.values() for word in words] + [fg.ADD_A, fg.ADD_B, fg.MUL_C, fg.MUL_D, fg.FLOAT_INTEGER]
    assert all(model.classify(w) == 'normal' for w in every if w != fg.FLOAT_INTEGER), 'operand is not a normal value'
    functions = {'div': model.div, 'sqrt': model.sqrt, 'fmac': model.fmac, 'contraction': model.fmac,
                 'add': model.add, 'mul': model.mul}
    for name, function in functions.items():
        operands = fg.operands_for(name)
        for mode in (0, 1):
            variants = {function(*operands, mode, flush) for flush in model.FLUSH_VARIANTS}
            assert len(variants) == 1, name + ': flush variants disagree'
            assert model.classify(variants.pop()) == 'normal', name + ': result is not a normal value'
    for name in ('div', 'sqrt', 'fmac', 'contraction', 'add', 'mul', 'float'):
        assert fg.operation(name, fg.operands_for(name), 0) != fg.operation(name, fg.operands_for(name), 1), name + ': modes agree'
    for mode in (0, 1):
        for name, other in (('fmac', model.fmac_double), ('contraction', fg.unfused)):
            fused = model.fmac(*fg.operands_for(name), mode)
            assert fused != other(*fg.operands_for(name), mode), name + ': fused equals the two-rounding result'
        assert (fg.operation('fmac', fg.operands_for('fmac'), mode)
                != fg.operation('contraction', fg.operands_for('contraction'), mode)), 'fused word equals the canary word'
    assert fg.compare_word(*fg.operands_for('compare')) == 0x35
    assert fg.operation('float', fg.operands_for('float'), 0) == 0x4b800002 and fg.operation('float', fg.operands_for('float'), 1) == 0x4b800001
    low, high = model.ftrc(chosen['ftrc'][0]), chosen['ftrc'][0]
    assert high >> 31 == 1 and 1024 <= abs(model.exact(high)) < 2 ** 31 and model.exact(high).denominator != 1
    assert low >> 31 == 1


def provenance():
    reviewed = fg.fixture()
    assert reviewed['source_sha256'] == {p: common.sha(ROOT / p, 1024 * 1024) for p in fg.SOURCES}
    assert fg.LITERALS.read_text() == fg.literals_text(), 'literals differ from the model'
    assert reviewed['oracle'] == json.loads(fg.LITERALS.read_text())['oracle']
    assert fg.source_operands() == fg.operand_words()
    check_search(PINNED_SEARCH, fg.select_operands())
    assert reviewed['flags'] == fg.FLOAT_FLAGS and fg.FLOAT_FLAGS != common.FLAGS
    assert '-m4-single-only' in fg.FLOAT_FLAGS and '-ffp-contract=off' in fg.FLOAT_FLAGS and '-m4-nofpu' not in fg.FLOAT_FLAGS
    operand_properties()
    code = stripped_source()
    scan_source(code)
    assert '-frounding-math' in fg.FLOAT_FLAGS and '-fno-fast-math' not in fg.FLOAT_FLAGS
    refused = [(w & m) == v for w in range(0x10000) for _, m, v in fg.FORMS if (w & m) == v and fg.later_float(w)]
    assert not refused, 'a listed form is also a refused form'
    oracle = reviewed['oracle']
    colours = [int(t['rgb565'], 16) for t in oracle['tiles']]
    assert len(colours) == 4 and 0 not in colours and len(set(colours)) == 4
    assert oracle['rounding_phases'] in (1, 2, 3)
    for pair in json.loads(fg.LITERALS.read_text())['differing_pairs']:
        assert pair['nearest'] != pair['toward_zero']
    allowed = fg.scene_words()
    controls = 0

    literal = json.loads(fg.LITERALS.read_text())
    literal['oracle']['results'][0]['results']['add']['bits'] = '0x%08x' % (int(literal['oracle']['results'][0]['results']['add']['bits'], 16) + 1)
    controls += expect_refusal('literal one ulp off', 'semantic_mismatch',
                               lambda: check_literals(json.dumps(literal, indent=2) + '\n'))

    flipped = copy.deepcopy(reviewed)
    flipped['oracle']['tiles'][0]['rgb565'] = '0x%04x' % (int(flipped['oracle']['tiles'][0]['rgb565'], 16) ^ 0xffff)
    controls += expect_refusal('flipped tile colour', 'semantic_mismatch: fixture oracle', lambda: check_fixture_data(flipped))

    edited = copy.deepcopy(reviewed)
    edited['source_sha256'][fg.SOURCES[0]] = '0' * 64
    controls += expect_refusal('source hash edit', 'identity_mismatch: float source', lambda: check_fixture_data(edited))

    flagged = copy.deepcopy(reviewed)
    flagged['flags'] = [f for f in flagged['flags'] if f != '-ffp-contract=off']
    controls += expect_refusal('fixture flag edit', 'identity_mismatch: float flags', lambda: check_fixture_data(flagged))

    controls += expect_refusal('program-only integer form', 'is not decoded in the scene profile',
                               lambda: fg.check_words([0x406A, 0x2189], allowed))  # and Rm,Rn
    controls += expect_refusal('refused FIPR', 'later-phase float form', lambda: fg.check_words([0xF1ED], allowed))
    controls += expect_refusal('refused FSRRA', 'later-phase float form', lambda: fg.check_words([0xF07D], allowed))
    controls += expect_refusal('refused FTRV', 'later-phase float form', lambda: fg.check_words([0xF1FD], allowed))
    fg.check_words([0xF004, 0xF005, 0xF02D, 0xF03D], allowed)  # compare and truncate are now in the allowed set
    controls += 1
    controls += expect_refusal('call', 'call, link-register save or sleep', lambda: fg.check_words([0x400B], allowed))
    consumer = (ROOT / 'tests/consumer/float.c').read_text()
    check_consumer(consumer, json.loads(fg.LITERALS.read_text()))
    literal_bits = consumer_literals(consumer)['results']
    off_by_ulp = consumer.replace('UINT32_C(0x%08x)' % literal_bits[1], 'UINT32_C(0x%08x)' % (literal_bits[1] ^ 1), 1)
    assert off_by_ulp != consumer
    controls += expect_refusal('consumer literal one ulp off', 'consumer_literal',
                               lambda: check_consumer(off_by_ulp, json.loads(fg.LITERALS.read_text())))
    off_tile = consumer.replace('UINT16_C(0x%04x)' % consumer_literals(consumer)['tiles'][0], 'UINT16_C(0x0001)', 1)
    controls += expect_refusal('consumer tile colour changed', 'consumer_literal',
                               lambda: check_consumer(off_tile, json.loads(fg.LITERALS.read_text())))
    fg.check_words([0x406A, 0xF008, 0xF00A, 0xF000, 0xF001, 0xF002, 0xE105], allowed)
    assert 0x2189 not in allowed and 0x8180 not in allowed
    source = (ROOT / 'tests/fixtures/sh4/compiled_float.c').read_text()

    def mutated(old, new):
        assert old in source, old
        text = source.replace(old, new, 1)
        return lambda: scan_source(re.sub(r'/\*.*?\*/', '', text, flags=re.S))
    controls += expect_refusal('non-volatile float literal', 'source_rule: float literal',
                               mutated('op[4] / op[5]', 'op[4] / 2.5f'))
    controls += expect_refusal('integer constant divisor', 'source_rule: integer constant in a float expression 2',
                               mutated('op[4] / op[5]', 'op[4] / 2'))
    controls += expect_refusal('integer constant float variable', 'source_rule: integer constant in a float expression 3',
                               mutated('const float one = op[20];', 'const float one = 3;'))
    controls += expect_refusal('integer constant in a comparison', 'source_rule: integer constant in a float expression 7',
                               mutated('if (x > y)', 'if (x > 7)'))
    controls += expect_refusal('double', 'source_rule: double', mutated('const float x = op[17];', 'const double x = op[17];'))
    controls += expect_refusal('include', 'source_rule: include', mutated('typedef unsigned int u32;', '#include <math.h>\ntypedef unsigned int u32;'))
    controls += expect_refusal('disallowed builtin', 'source_rule: builtin', mutated('__builtin_fabsf(', '__builtin_floorf('))
    controls += expect_refusal('library call', 'source_rule: library call', mutated('__builtin_sqrtf(op[6])', 'sqrtf(op[6])'))
    controls += expect_refusal('static data', 'source_rule: static data',
                               mutated('static const volatile u32 integer_operand', 'static unsigned int counter = 1U;\nstatic const volatile u32 integer_operand'))
    every = [match for _, _, match in fg.FORMS] + [match for _, _, match in fg.SUPPORT_FORMS]
    fg.check_forms(every)
    without_sqrt = [w for w in every if (w & 0xF0FF) != 0xF06D]
    controls += expect_refusal('missing form', 'missing_form FSQRT', lambda: fg.check_forms(without_sqrt))
    edited_search = dict(PINNED_SEARCH)
    edited_search['sqrt'] = (PINNED_SEARCH['sqrt'][0] ^ 1,)
    controls += expect_refusal('operand search differs', 'semantic_mismatch: operand search',
                               lambda: check_search(edited_search, fg.select_operands()))
    literal_bits = consumer_literals(consumer)['results']
    off_by_unit = consumer.replace('UINT32_C(0x%08x)' % literal_bits[10], 'UINT32_C(0x%08x)' % (literal_bits[10] + 1), 1)
    assert off_by_unit != consumer
    controls += expect_refusal('consumer literal off at index 10', 'consumer_literal',
                               lambda: check_consumer(off_by_unit, json.loads(fg.LITERALS.read_text())))
    good = {'schema': 1, 'status': 'passed', 'mode': 'split', 'image_bytes': 804, 'core_identity': 'identity',
            'observations': ['determinism_split'], 'checks': 183}

    def report(change):
        return types.SimpleNamespace(returncode=0, stderr='', stdout=json.dumps({**good, **change}))
    assert fg.validate_determinism(report({}), 'split', 804, 'identity')['checks'] == 183
    controls += expect_refusal('determinism report with a wrong mode', 'float determinism protocol split',
                               lambda: fg.validate_determinism(report({'mode': 'reset'}), 'split', 804, 'identity'))
    controls += expect_refusal('determinism report with a wrong observation name', 'float determinism protocol split',
                               lambda: fg.validate_determinism(report({'observations': ['determinism_reset']}), 'split', 804, 'identity'))
    controls += expect_refusal('determinism report with zero checks', 'float determinism protocol split',
                               lambda: fg.validate_determinism(report({'checks': 0}), 'split', 804, 'identity'))
    # The counts are exact, not floors: one too few or one too many is refused in every mode.
    assert {mode: expected for mode, (_, expected) in fg.DETERMINISM.items()} == {'split': 183, 'reset': 3, 'two-instance': 3}
    for mode, (name, expected) in fg.DETERMINISM.items():
        base = {'mode': mode, 'observations': [name]}
        assert fg.validate_determinism(report({**base, 'checks': expected}), mode, 804, 'identity')['checks'] == expected
    controls += expect_refusal('split checks one below', 'float determinism protocol split',
                               lambda: fg.validate_determinism(report({'checks': 182}), 'split', 804, 'identity'))
    controls += expect_refusal('split checks one above', 'float determinism protocol split',
                               lambda: fg.validate_determinism(report({'checks': 184}), 'split', 804, 'identity'))
    controls += expect_refusal('reset checks one below', 'float determinism protocol reset',
                               lambda: fg.validate_determinism(report({'mode': 'reset', 'observations': ['determinism_reset'], 'checks': 2}), 'reset', 804, 'identity'))
    controls += expect_refusal('two-instance checks one below', 'float determinism protocol two-instance',
                               lambda: fg.validate_determinism(report({'mode': 'two-instance', 'observations': ['determinism_two_instance'], 'checks': 2}),
                                                               'two-instance', 804, 'identity'))
    positive = {'schema': 1, 'status': 'passed', 'image_bytes': 804, 'core_identity': 'identity', 'observations': fg.OBSERVATIONS,
                'retired': fg.EXPECTED_RETIRED}
    assert fg.validate_report(types.SimpleNamespace(returncode=0, stderr='', stdout=json.dumps(positive)), 804, 'identity')['retired'] == 4710
    controls += expect_refusal('positive report with another retired count', 'float protocol',
                               lambda: fg.validate_report(types.SimpleNamespace(returncode=0, stderr='',
                                                          stdout=json.dumps({**positive, 'retired': 4709})), 804, 'identity'))
    for label, old, new in (('consumer retired pin changed', '#define EXPECTED_RETIRED 4710U', '#define EXPECTED_RETIRED 4711U'),
                            ('consumer status load count changed', '#define STATUS_LOADS 3U', '#define STATUS_LOADS 2U')):
        assert old in consumer
        controls += expect_refusal(label, 'consumer_literal',
                                   lambda old=old, new=new: check_consumer(consumer.replace(old, new, 1), json.loads(fg.LITERALS.read_text())))
    source_text = fg.SOURCE.read_text()
    assert fg.fused_calls(source_text) == 2
    fg.check_fused([0xF10E, 0xF00E, 0x0009], source_text)
    controls += expect_refusal('extra multiply-add word', 'contracted multiply-add',
                               lambda: fg.check_fused([0xF10E, 0xF00E, 0xF20E, 0x0009], source_text))
    print('PASS: float_guest provenance controls=' + str(controls))
    return 0


def admission(manifest):
    path = Path(manifest)
    if not path.is_absolute():
        path = ROOT / path
    if not path.is_file():
        print('missing_artifact: float guest manifest ' + str(manifest), file=sys.stderr)
        return 1
    try:
        root = fg.workspace(path.parent.parent)
        toolchain = common.workspace('build-phase9')
        fg.admit(root, toolchain, selected=path)
    except (common.Refusal, OSError, ValueError, KeyError, TypeError) as error:
        print(str(error), file=sys.stderr)
        return 1
    print('PASS: float_guest admission')
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--group', choices=('provenance', 'admission'), required=True)
    p.add_argument('--manifest')
    a = p.parse_args()
    if a.group == 'provenance':
        return provenance()
    if not a.manifest:
        p.error('admission needs --manifest')
    return admission(a.manifest)


if __name__ == '__main__':
    raise SystemExit(main())
