"""Admit the timer-paced guest evidence (stdlib only, run as python3 -I with asserts on).

Group admission (local tier): the retained paced guest build passes strict admission and each counted
control on a temporary copy is refused with its own reason.
Group provenance (portable): the two scene encodings the paced guest needs (AND #imm,R0 and SHLD Rm,Rn)
carry manual citations, the guest words of tests/test_paced_state.c resolve to them, every expected
row of that suite agrees with a second statement of the cited rule, and every counted control is rejected.
Group mutation (portable): exact-once textual mutants of a scratch copy of the Core, each required to fail
the paced decode suite in the group meant to catch it, with a baseline control and lane self-controls.
Group crosscheck (local tier): sh-elf-as words equal every guest array of the suite and the vector trampoline.
Semantic truth stays in the C suite; this file only admits what the suite executes."""
import argparse
import concurrent.futures
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import shutil
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
FIXTURES = ROOT / 'tests/fixtures/sh4'
REVIEWED_PIN = '300389f55aa45b442ca334aa41b1f43da55d79838927c7641425a192b4bb1c6d'
CC_FLAGS = ['-std=c17', '-O1', '-Wall', '-Wextra', '-Wpedantic']
CHILD_TIMEOUT = 60
EXPECTED_ADMISSION_CONTROLS = 8
EXPECTED_PROVENANCE_CONTROLS = 14
EXPECTED_SELF_CONTROLS = 4
CITATION_PREFIX = 'R01UH0456EJ0702 Rev. 7.02, chapter 7 Instruction Set, Table 7.'
PADS = {'PAD1': 0x11111111, 'PAD2': 0x22222222, 'PAD3': 0x33333333}
SCENE_STACK = 0x8CFFFFFC
TAIL_WORDS = [0x4F03, 0x4F23, 0x4F33, 0x4F43]
SUITE_ARRAY_PREFIX = 'suite_paced_'

# (id, encoding, anchor text, replacement, group that must catch it). Every anchor must occur exactly once in the Core.
AND_ARM = 'machine->state.gpr[0] &= (uint32_t)(opcode & UINT16_C(0x00ff));'
AND_ROW = '{UINT16_C(0xff00), UINT16_C(0xc900), DB_ROW_SCENE, 0U, DB_OP_AND_IMM},'
SHLD_ROW = '{UINT16_C(0xf00f), UINT16_C(0x400d), DB_ROW_SCENE, 0U, DB_OP_SHLD},'
SHLD_LEFT = 'machine->state.gpr[n] <<= amount;'
SHLD_RIGHT = 'machine->state.gpr[n] = amount != 0U ? machine->state.gpr[n] >> (32U - amount) : 0U;'
MUTATIONS = [
    ('and-or-operator', 'and-imm-r0', AND_ARM, 'machine->state.gpr[0] |= (uint32_t)(opcode & UINT16_C(0x00ff));', 'literals'),
    ('and-sign-extended-immediate', 'and-imm-r0', AND_ARM,
     'machine->state.gpr[0] &= (uint32_t)(int32_t)(int8_t)(opcode & UINT16_C(0x00ff));', 'literals'),
    ('and-decode-mask-widened', 'and-imm-r0', AND_ROW,
     '{UINT16_C(0xfd00), UINT16_C(0xc900), DB_ROW_SCENE, 0U, DB_OP_AND_IMM},', 'neighbours'),
    ('and-scene-gate-removed', 'and-imm-r0', AND_ROW,
     '{UINT16_C(0xff00), UINT16_C(0xc900), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_AND_IMM},', 'diagnostic'),
    ('shld-direction', 'shld', 'machine->state.gpr[n] <<= amount;', 'machine->state.gpr[n] >>= amount;', 'literals'),
    ('shld-count-mask', 'shld', 'const unsigned amount = (unsigned)(control & UINT32_C(31));',
     'const unsigned amount = (unsigned)(control & UINT32_C(15));', 'literals'),
    ('shld-negative-count', 'shld', 'machine->state.gpr[n] >> (32U - amount) : 0U;', 'machine->state.gpr[n] >> amount : 0U;', 'literals'),
    ('shld-sign-test-inverted', 'shld', 'if ((control & UINT32_C(0x80000000)) == 0U)', 'if ((control & UINT32_C(0x80000000)) != 0U)', 'literals'),
    ('shld-decode-mask-widened', 'shld', SHLD_ROW,
     '{UINT16_C(0xf00d), UINT16_C(0x400d), DB_ROW_SCENE, 0U, DB_OP_SHLD},', 'neighbours'),
    ('shld-scene-gate-removed', 'shld', SHLD_ROW,
     '{UINT16_C(0xf00f), UINT16_C(0x400d), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_SHLD},', 'diagnostic'),
    # A decode that also writes a register or system register it must not touch. Each is observed by the whole-machine
    # comparison of the executed rows, not by an operand check.
    ('and-clobbers-r4', 'and-imm-r0', AND_ARM, AND_ARM + ' machine->state.gpr[4] = UINT32_C(0xdeadbeef);', 'literals'),
    ('and-clobbers-r12', 'and-imm-r0', AND_ARM, AND_ARM + ' machine->state.gpr[12] = UINT32_C(0xdeadbeef);', 'literals'),
    ('and-clobbers-r15', 'and-imm-r0', AND_ARM, AND_ARM + ' machine->state.gpr[15] ^= 1U;', 'literals'),
    ('and-clobbers-sr', 'and-imm-r0', AND_ARM, AND_ARM + ' machine->sr ^= 1U;', 'literals'),
    ('and-clobbers-vbr', 'and-imm-r0', AND_ARM, AND_ARM + ' machine->vbr ^= 4U;', 'literals'),
    ('and-writes-the-rn-field', 'and-imm-r0', AND_ARM, AND_ARM + ' machine->state.gpr[n] = 0U;', 'literals'),
    ('shld-clobbers-r4', 'shld', SHLD_LEFT, '{ ' + SHLD_LEFT + ' if (n != 4U) machine->state.gpr[4] = 0xdeadbeefU; }', 'literals'),
    ('shld-right-clobbers-r4', 'shld', SHLD_RIGHT, '{ ' + SHLD_RIGHT + ' if (n != 4U) machine->state.gpr[4] = 0xdeadbeefU; }', 'literals'),
    ('shld-clobbers-r15', 'shld', SHLD_LEFT, '{ ' + SHLD_LEFT + ' if (n != 15U) machine->state.gpr[15] ^= 1U; }', 'literals'),
    ('shld-clobbers-vbr', 'shld', SHLD_LEFT, '{ ' + SHLD_LEFT + ' machine->vbr ^= 4U; }', 'literals'),
    # The T bit is not changed by either form, and a listed word in a delay slot behaves as it does outside one.
    ('and-clears-t', 'and-imm-r0', AND_ARM, AND_ARM + ' machine->state.t = 0U;', 'literals'),
    ('shld-sets-t', 'shld', SHLD_LEFT, '{ ' + SHLD_LEFT + ' machine->state.t = 1U; }', 'literals'),
    ('shld-clears-t', 'shld', SHLD_LEFT, '{ ' + SHLD_LEFT + ' machine->state.t = 0U; }', 'literals'),
    ('and-in-slot-clobbers-r0', 'and-imm-r0', AND_ARM,
     AND_ARM + ' if (machine->state.pending_branch != 0U) machine->state.gpr[0] = 0U;', 'slot'),
    ('shld-in-slot-ignored', 'shld', SHLD_LEFT, '{ if (machine->state.pending_branch == 0U) ' + SHLD_LEFT + ' }', 'slot'),
]
EXPECTED_MUTANTS = len(MUTATIONS)
COMMENT_ONLY = ('comment-only', 'and-imm-r0',
                '/* AND #imm,R0: the immediate is zero-extended; no other register and not T changes. */',
                '/* AND #imm,R0: the immediate is zero-extended; no other register and T is not changed. */', 'literals')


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


def absolute(path):
    path = Path(path)
    return path if path.is_absolute() else (ROOT / path)


def read_text(path, maximum):
    return bounded(path, maximum).decode('utf-8')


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


def guest_texts(source):
    """name -> [(word, id, asm text)] for every suite_paced_*_words array; a word without an 'ID | ASM' comment fails."""
    guests = {}
    for name in [n for n in table_names(source, SUITE_ARRAY_PREFIX) if n.endswith('_words')]:
        body = table_body(source, name)
        items = re.findall(r'UINT16_C\(0x([0-9A-Fa-f]{4})\)\s*,?\s*/\*\s*(.*?)\s*\|\s*(.*?)\s*\*/', body)
        assert items and len(items) == len(re.findall(r'UINT16_C\(', body)), 'word without an id | text comment: ' + name
        guests[name] = [(int(word, 16), ident, text) for word, ident, text in items]
    return guests


def number(token):
    token = token.strip()
    found = re.fullmatch(r'UINT(?:16|32)_C\(0x([0-9A-Fa-f]+)\)', token)
    if found:
        return int(found.group(1), 16)
    assert token in PADS, 'unparsed value token: ' + token
    return PADS[token]


def numbers(text):
    return [number(item) for item in text.split(',') if item.strip()]


def rows(source, table, pattern):
    """Total gate: every '{"' row of the table parses, so an unparsed row fails instead of being skipped."""
    body = table_body(source, table)
    found = re.findall(pattern, body)
    assert found and len(found) == body.count('{"'), 'unparsed rows: ' + table
    return found


# ---- the second statement of the two rules (author-derived from the cited descriptions) ------
def shld(value, control):
    amount = control & 31
    if control & 0x80000000 == 0:
        return (value << amount) & 0xFFFFFFFF
    return value >> (32 - amount) if amount else 0


def apply_rule(ident, word, registers):
    """The cited rule of one listed encoding applied to a register list; no other register and not T changes."""
    registers = list(registers)
    if ident == 'and-imm-r0':
        registers[0] &= word & 0xFF
    elif ident == 'shld':
        destination, source = (word >> 8) & 15, (word >> 4) & 15
        registers[destination] = shld(registers[destination], registers[source])
    else:
        raise AssertionError('no rule for ' + ident)
    return registers


def resolve(word, encodings):
    found = [item['id'] for item in encodings if (word & int(item['mask'], 16)) == int(item['match'], 16)]
    assert len(found) <= 1, 'word %04X names more than one literal' % word
    return found[0] if found else None


def pattern_mask_match(pattern):
    assert re.fullmatch(r'[01a-z]{16}', pattern), 'malformed pattern: ' + pattern
    mask = match = 0
    for char in pattern:
        mask, match = mask << 1, match << 1
        if char in '01':
            mask |= 1
            match |= int(char)
    return mask, match


def marker_base(suite, guests):
    """The register file every executed row starts from, derived from the prefix words (a second statement of
    what MOV #imm,Rn does) and compared with the literal marker table of the suite. R15 is the stack pointer the
    readback tail leaves: the profile stack top less four bytes for each of the tail words."""
    prefix = [word for word, _, _ in guests['suite_paced_marker_words']]
    registers = [None] * 16
    for word in prefix:
        if word & 0xF000 == 0xE000:
            immediate = word & 0xFF
            index = (word >> 8) & 15
            assert registers[index] is None, 'prefix sets a register twice: r%d' % index
            registers[index] = immediate | 0xFFFFFF00 if immediate & 0x80 else immediate
        else:
            assert word == 0x0009, 'prefix word that is neither MOV #imm nor NOP: %04X' % word
    assert len(prefix) % 2 == 0 and registers[15] is None and None not in registers[:15], 'prefix does not set exactly R0-R14'
    assert len(set(registers[:15])) == 15 and 0 not in registers[:15], 'prefix markers must be distinct and non-zero'
    assert numbers(table_body(suite, 'suite_paced_markers')) == registers[:15], 'marker table differs from the prefix words'
    for name, items in guests.items():
        if name != 'suite_paced_marker_words':
            tail = [word for word, ident, _ in items if ident == 'core:stc-l']
            assert tail == TAIL_WORDS, 'readback tail of %s is not STC.L SR, VBR, SSR and SPC,@-R15' % name
    registers[15] = SCENE_STACK - 4 * len(TAIL_WORDS)
    return registers


def check_row_tables(suite, encodings, guests):
    """Every expected row names a literal id (its word resolves to one and its values equal the rule applied to the
    whole register file, so every other register stays at its marker) or is a derived neighbour (its word resolves
    to no literal). Returns counts for the PASS line."""
    base = marker_base(suite, guests)
    linked = derived = 0
    for name, word, t_before, inputs, outputs in rows(
            suite, 'suite_paced_value_rows', r'\{"([a-z0-9-]+)",\s*UINT16_C\(0x([0-9A-F]{4})\),\s*(\d)U,\s*\{([^{}]*)\},\s*\{([^{}]*)\}\}'):
        word, before, after = int(word, 16), numbers(inputs), numbers(outputs)
        ident = resolve(word, encodings)
        assert ident is not None, 'value row %s names no literal id' % name
        assert len(before) == len(after) == 4 and t_before in ('0', '1'), 'value row shape: ' + name
        result = apply_rule(ident, word, before + base[4:])
        assert result == after + base[4:], 'expected value of %s differs from the rule of %s' % (name, ident)
        linked += 1
    for name, word, r0, r1, out12, out13 in rows(
            suite, 'suite_paced_high_rows',
            r'\{"([a-z0-9-]+)",\s*UINT16_C\(0x([0-9A-F]{4})\),\s*UINT32_C\(0x([0-9A-F]{8})\),\s*UINT32_C\(0x([0-9A-F]{8})\),\s*'
            r'UINT32_C\(0x([0-9A-F]{8})\),\s*UINT32_C\(0x([0-9A-F]{8})\)\}'):
        word, registers = int(word, 16), list(base)
        registers[0], registers[1], registers[12], registers[13] = int(r0, 16), int(r1, 16), int(r0, 16), int(r1, 16)
        ident = resolve(word, encodings)
        assert ident is not None, 'high row %s names no literal id' % name
        expected = list(registers)
        expected[12], expected[13] = int(out12, 16), int(out13, 16)
        assert apply_rule(ident, word, registers) == expected, \
            'expected value of %s differs from the rule of %s' % (name, ident)
        linked += 1
    for name, word, r0 in rows(suite, 'suite_paced_slot_rows', r'\{"([a-z0-9-]+)",\s*UINT16_C\(0x([0-9A-F]{4})\),\s*UINT32_C\(0x([0-9A-F]{8})\)\}'):
        word, registers = int(word, 16), list(base)
        registers[0], registers[3] = 85, 5
        ident = resolve(word, encodings)
        assert ident is not None, 'slot row %s names no literal id' % name
        expected = list(registers)
        expected[0] = int(r0, 16)
        assert apply_rule(ident, word, registers) == expected, 'expected value of %s differs from the rule of %s' % (name, ident)
        linked += 1
    word_pattern = r'\{"([a-z0-9-]+)",\s*UINT16_C\(0x([0-9A-F]{4})\)\}'
    for table in ('suite_paced_anchor_rows', 'suite_paced_listed_rows'):
        for name, word in rows(suite, table, word_pattern):
            assert resolve(int(word, 16), encodings) is not None, 'listed row %s names no literal id' % name
            linked += 1
    for name, word in rows(suite, 'suite_paced_refused_rows', word_pattern):
        ident = resolve(int(word, 16), encodings)
        assert ident is None, 'refused word %s decodes as %s' % (name, ident)
        derived += 1
    for name in rows(suite, 'suite_paced_decoded_rows', r'\{"([a-z0-9-]+)",\s*\{'):
        derived += 1
    return {'linked': linked, 'derived': derived}


def admit_literals(record, context):
    suite, fixture = context['suite'], context['fixture']
    assert set(record) == {'schema', 'fixture_id', 'reference', 'second_source', 'kinds', 'probe', 'encodings', 'trampoline',
                           'model', 'red_run', 'independence_limit'}, 'key inventory'
    assert record['schema'] == 1 and record['fixture_id'] == 'dreamblast-sh4-paced-literals-v1'
    assert record['reference']['document'] == 'R01UH0456EJ0702' and record['second_source']['document'] == 'ADCS 7182230F', 'documents'
    # the listed encodings: manual citation, second reading, pattern agreeing with mask and match, example words in the mask
    encodings = record['encodings']
    ids = [item['id'] for item in encodings]
    assert ids == ['and-imm-r0', 'shld'], 'encoding inventory'
    for item in encodings:
        for key in ('id', 'mnemonic', 'pattern', 'mask', 'match', 'kind', 'citation', 'second_source', 'semantics', 'examples'):
            assert key in item or key == 'second_source', 'encoding key ' + key
        assert isinstance(item.get('second_source'), str) and 'ADCS 7182230F' in item['second_source'], 'missing second source: ' + item['id']
        assert item['kind'] == 'M' and item['citation'].startswith(CITATION_PREFIX), 'citation: ' + item['id']
        assert pattern_mask_match(item['pattern']) == (int(item['mask'], 16), int(item['match'], 16)), 'pattern disagrees with mask or match: ' + item['id']
        assert len(item['examples']) >= 5, 'too few example words: ' + item['id']
        for example in item['examples']:
            word = int(example['word'], 16)
            assert (word & int(item['mask'], 16)) == int(item['match'], 16), 'example word %04X fails the mask of %s' % (word, item['id'])
            assert example['asm'] and resolve(word, encodings) == item['id'], 'example word of %s' % item['id']
    # the vector trampoline words equal the reviewed fixture and carry citations
    assert [int(item['word'], 16) for item in record['trampoline']] == fixture['trampoline'] == [0xD001, 0x402B, 0x0009, 0x0009], 'trampoline words'
    assert all(item['asm'] and item['citation'].startswith('R01UH0456EJ0702 Rev. 7.02') for item in record['trampoline']), 'trampoline citation'
    # every guest word of the suite resolves: a literal id satisfies its mask and match, core:NAME words are counted
    guests = guest_texts(suite)
    assert sorted(guests) == ['suite_paced_high_words', 'suite_paced_marker_words', 'suite_paced_slot_words',
                              'suite_paced_value_words'], 'guest inventory'
    words = core = data = linked_words = 0
    for name, items in guests.items():
        for word, ident, _ in items:
            words += 1
            if ident.startswith('data:'):
                data += 1
            elif ident.startswith('core:'):
                assert re.fullmatch(r'core:[a-z][a-z0-9-]*', ident), 'core id shape: ' + ident
                core += 1
            else:
                entry = next((item for item in encodings if item['id'] == ident), None)
                assert entry is not None, 'unknown id: ' + ident
                assert (word & int(entry['mask'], 16)) == int(entry['match'], 16), 'word %04X is not %s' % (word, ident)
                linked_words += 1
    assert linked_words >= 3 and core >= 10, 'guest word inventory is too small'
    # every expected row of the suite
    stats = check_row_tables(suite, encodings, guests)
    # the probe: its unsupported list is the encoding ids and its image is the admitted image
    probe = record['probe']
    assert probe['unsupported'] == ids, 'probe.unsupported differs from the listed encodings'
    assert probe['image_sha256'] == fixture['image']['sha256'] and probe['image_bytes'] == fixture['image']['bytes'], \
        'probe image differs from the admitted image digest'
    assert probe['source_sha256'] == sha256(context['source']), 'probe source differs from the guest source'
    # the red run stopped on a listed encoding and the suite failed on it
    red = record['red_run']
    assert red['stop'] == 'DB_STOP_UNSUPPORTED_OPCODE' and red['suite_exit_code'] == 1, 'red run stop'
    assert resolve(int(red['opcode'], 16), encodings) is not None, 'red run opcode is not a listed encoding'
    line = re.fullmatch(r'FAIL group=literals reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x[0-9A-F]{8} opcode=0x([0-9A-F]{4})', red['suite_line'])
    assert line and resolve(int(line.group(1), 16), encodings) is not None, 'red run suite line'
    # the model entries: kinds, and the declared time model is synthetic
    assert [item['id'] for item in record['model']][:3] == ['paced-tcor0', 'paced-divisor', 'paced-period'] and \
        all(item['kind'] in ('S', 'D') for item in record['model']), 'model entries'
    # rights and independence
    assert fixture['rights'] == context['rights'], 'rights changed'
    assert 'not an independent oracle' in record['independence_limit'] and 'no second reader' in record['independence_limit'], 'independence limit'
    assert sha256(canonical(record)) == REVIEWED_PIN, 'reviewed paced literals changed'
    return {'literals': len(encodings) + len(record['trampoline']) + len(record['model']), 'words': words + len(record['trampoline']),
            'core': core, 'data': data, 'linked_words': linked_words, **stats}


def load_context(root=ROOT):
    fixtures = root / 'tests/fixtures/sh4'
    literals_bytes = bounded(fixtures / 'paced_literals.json', 262144)
    return {
        'literals_bytes': literals_bytes,
        'fixture': strict_json(bounded(fixtures / 'compiled_paced.json', 262144)),
        'suite': read_text(root / 'tests/test_paced_state.c', 1048576),
        'source': bounded(fixtures / 'compiled_paced.c', 1048576),
        'rights': {'code': 'original-local-authorized', 'assets': 'none', 'runtime': 'none-linked',
                   'generated_binary': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'},
    }


def expect_rejected(name, fragment, record, context):
    try:
        admit_literals(record, context)
    except AssertionError as error:
        assert fragment in str(error), 'control %s rejected for the wrong reason: %s' % (name, error)
        print('CONTROL %s rejected: %s' % (name, str(error)[:96]))
        return 1
    raise RuntimeError('Admission accepted incorrect ' + name)


def provenance():
    context = load_context()
    record = strict_json(context['literals_bytes'])
    stats = admit_literals(record, context)
    print('ADMITTED paced literals: %d encodings, %d guest words (%d core, %d data, %d listed), %d expected rows linked, %d derived' % (
        len(record['encodings']), stats['words'], stats['core'], stats['data'], stats['linked_words'], stats['linked'], stats['derived']))
    controls = 0

    def fresh():
        return copy.deepcopy(record), {key: copy.deepcopy(value) for key, value in context.items()}

    rec, ctx = fresh()
    rec['encodings'][0]['citation'] = rec['encodings'][0]['citation'].replace('R01UH0456EJ0702', 'R01UH0456EJ0000', 1)
    controls += expect_rejected('changed-citation', 'citation: and-imm-r0', rec, ctx)
    rec, ctx = fresh()
    del rec['encodings'][1]['second_source']
    controls += expect_rejected('missing-second-source', 'missing second source', rec, ctx)
    rec, ctx = fresh()
    rec['encodings'][0]['examples'][0]['word'] = '0x0900'
    controls += expect_rejected('example-word-fails-mask', 'fails the mask', rec, ctx)
    rec, ctx = fresh()
    rec['encodings'][0]['pattern'] = '11001000iiiiiiii'
    controls += expect_rejected('pattern-disagrees-with-match', 'pattern disagrees', rec, ctx)
    rec, ctx = fresh()
    del rec['red_run']
    controls += expect_rejected('removed-red-run', 'key inventory', rec, ctx)
    text = context['literals_bytes'].decode('utf-8')
    duplicated = text.replace('"schema": 1,', '"schema": 1,\n  "schema": 1,', 1).encode()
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
    ctx['fixture']['rights']['redistribution'] = 'authorized'
    controls += expect_rejected('rights-authorized', 'rights changed', rec, ctx)
    rec, ctx = fresh()
    rec['independence_limit'] = rec['independence_limit'].replace('not an independent oracle', 'an independent oracle', 1)
    controls += expect_rejected('independence-text-removed', 'independence limit', rec, ctx)
    rec, ctx = fresh()
    assert 'UINT16_C(0xC900), /* and-imm-r0 |' in ctx['suite']
    ctx['suite'] = ctx['suite'].replace('UINT16_C(0xC900), /* and-imm-r0 |', 'UINT16_C(0xC900), /* shld |', 1)
    controls += expect_rejected('word-names-wrong-family', 'is not shld', rec, ctx)
    rec, ctx = fresh()
    row = '{"and-zero-mask", UINT16_C(0xC900), 0U, {UINT32_C(0xFFFFFFFF), PAD1, PAD2, PAD3}, {UINT32_C(0x00000000), PAD1, PAD2, PAD3}}'
    assert ctx['suite'].count(row) == 1
    ctx['suite'] = ctx['suite'].replace(row, row.replace('{UINT32_C(0x00000000), PAD1', '{UINT32_C(0x00000001), PAD1'), 1)
    controls += expect_rejected('wrong-expected-value', 'differs from the rule', rec, ctx)
    rec, ctx = fresh()
    assert '{"shad", UINT16_C(0x403C)}' in ctx['suite']
    ctx['suite'] = ctx['suite'].replace('{"shad", UINT16_C(0x403C)}', '{"shad", UINT16_C(0x403D)}', 1)
    controls += expect_rejected('refused-neighbour-decodes', 'decodes as shld', rec, ctx)
    rec, ctx = fresh()
    assert 'UINT32_C(0xFFFFFF94),' in ctx['suite']
    ctx['suite'] = ctx['suite'].replace('UINT32_C(0xFFFFFF94),', 'UINT32_C(0xFFFFFF84),', 1)
    controls += expect_rejected('marker-table-differs-from-prefix', 'marker table differs', rec, ctx)
    rec, ctx = fresh()
    rec['probe']['image_sha256'] = '0' * 64
    controls += expect_rejected('probe-image-not-admitted', 'admitted image digest', rec, ctx)
    rec, ctx = fresh()
    rec['probe']['unsupported'] = ['shld']
    controls += expect_rejected('probe-unsupported-changed', 'probe.unsupported', rec, ctx)
    assert controls == EXPECTED_PROVENANCE_CONTROLS, 'ran %d provenance controls, expected %d' % (controls, EXPECTED_PROVENANCE_CONTROLS)
    print('PASS: paced_provenance literals=%d words=%d controls=%d/%d rejected' % (
        stats['literals'], stats['words'], controls, EXPECTED_PROVENANCE_CONTROLS))


# ---- mutation lane (portable): needs only a C compiler -----------------------------------------
def compile_and_run(artifact, cc, includes, directory, args):
    """Compiles tests/test_paced_state.c and every Core source file of a scratch tree; returns (compile result, run result)."""
    binary = directory / 'suite'
    command = [cc] + CC_FLAGS + ['-I' + str(includes[0]), '-I' + str(includes[1]), str(directory / 'tests/test_paced_state.c'),
                                 *[str(path) for path in sorted((directory / 'src').glob('*.c'))], '-o', str(binary)]
    built = artifact.execute(command, timeout=CHILD_TIMEOUT)
    if built.returncode != 0:
        return built, None
    return built, artifact.execute([binary] + args, timeout=CHILD_TIMEOUT)


def make_tree(parent, core_text, suite_text):
    tree = Path(tempfile.mkdtemp(prefix='mutant-', dir=parent))
    (tree / 'src').mkdir()
    (tree / 'tests').mkdir()
    for name, text in core_text.items():
        (tree / 'src' / name).write_text(text, encoding='utf-8')
    (tree / 'src/db_internal.h').write_text(read_text(ROOT / 'src/db_internal.h', 65536), encoding='utf-8')
    (tree / 'tests/test_paced_state.c').write_text(suite_text, encoding='utf-8')
    return tree


def apply_mutation(core, old, new):
    """core maps each Core source file name to its text; the anchor must match exactly once across all files."""
    assert new != old, 'mutation does not change the text'
    count = sum(text.count(old) for text in core.values())
    assert count == 1, 'mutation anchor matches %d times, not exactly once' % count
    return {name: text.replace(old, new) for name, text in core.items()}


def run_mutant(artifact, cc, includes, parent, core, suite, mutation):
    ident, _, old, new, group = mutation
    tree = make_tree(parent, apply_mutation(core, old, new), suite)
    built, ran = compile_and_run(artifact, cc, includes, tree, ['--group', group])
    assert built.returncode == 0, 'lane error: mutant %s did not compile: %s' % (ident, built.stderr[-300:])
    first = ran.stderr.splitlines()[0] if ran.stderr.splitlines() else ''
    if ran.returncode == 0:
        return 'survived', ''
    assert ran.returncode == 1 and first.startswith('FAIL group=' + group), \
        'lane error: mutant %s ended with exit %d and "%s" instead of a failure in group %s' % (ident, ran.returncode, first[:80], group)
    # The suite prints __FILE__, which is absolute inside the scratch tree; keep only the part that names the repository file.
    return 'killed', first.replace(str(tree) + '/', '')


def mutation_lane(args):
    artifact = module('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
    cc = str(args.cc)
    includes = (absolute(args.include), absolute(args.generated))
    core = {Path(item).name: read_text(absolute(item), 262144) for item in args.core}
    suite = read_text(absolute(args.suite), 1048576)
    encodings = [item[1] for item in MUTATIONS]
    for ident in ('and-imm-r0', 'shld'):
        kinds = [item[4] for item in MUTATIONS if item[1] == ident]
        assert len(kinds) - kinds.count('diagnostic') >= 2 and 'diagnostic' in kinds, 'mutant coverage of ' + ident
    assert sorted(set(encodings)) == ['and-imm-r0', 'shld']
    with tempfile.TemporaryDirectory(prefix='dreamblast-paced-lane-') as scratch:
        parent = Path(scratch)
        # baseline control: the unmutated copy compiles and passes every group, so a broken environment cannot look like kills
        tree = make_tree(parent, core, suite)
        built, ran = compile_and_run(artifact, cc, includes, tree, [])
        assert built.returncode == 0, 'baseline did not compile: ' + built.stderr[-400:]
        assert ran.returncode == 0 and 'PASS: paced_state' in ran.stdout, 'baseline suite failed: ' + ran.stderr[-400:]
        print('BASELINE unmutated copy passes every paced_state group')
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            outcomes = list(pool.map(lambda item: run_mutant(artifact, cc, includes, parent, core, suite, item), MUTATIONS))
        killed = sum(1 for outcome, _ in outcomes if outcome == 'killed')
        for item, (outcome, first) in zip(MUTATIONS, outcomes):
            assert str(parent) not in first, 'lane error: the first failing line of %s still names the scratch tree' % item[0]
            print('MUTANT %s %s by group %s' % (item[0], outcome, item[4]))
            print('FIRST-FAILURE %s %s' % (item[0], first))
        assert killed == EXPECTED_MUTANTS, 'survivors: ' + ', '.join(item[0] for item, (outcome, _) in zip(MUTATIONS, outcomes) if outcome != 'killed')
        # lane self-controls, counted: each is rejected for its own reason
        selfs = 0
        for label, fragment, action in (
                ('zero-matches', 'matches 0 times', lambda: apply_mutation(core, 'no such anchor in the core', 'x')),
                ('two-matches', 'matches 2 times', lambda: apply_mutation(core, 'tmu_extra_level(machine, 1)', 'tmu_extra_level(machine, 1) /* twice */')),
                ('unchanged', 'does not change the text', lambda: apply_mutation(core, AND_ARM, AND_ARM))):
            try:
                action()
            except AssertionError as error:
                assert fragment in str(error), 'self-control %s rejected for the wrong reason: %s' % (label, error)
                print('SELF-CONTROL %s rejected: %s' % (label, str(error)[:80]))
                selfs += 1
            else:
                raise RuntimeError('Lane accepted incorrect ' + label)
        assert run_mutant(artifact, cc, includes, parent, core, suite, COMMENT_ONLY)[0] == 'survived', \
            'a comment-only edit must be reported as survived'
        print('SELF-CONTROL comment-only reported as survived')
        selfs += 1
        assert selfs == EXPECTED_SELF_CONTROLS, 'ran %d self-controls, expected %d' % (selfs, EXPECTED_SELF_CONTROLS)
    print('PASS: paced_mutation_lane baseline=pass killed=%d/%d self-controls=%d/%d' % (killed, EXPECTED_MUTANTS, selfs, EXPECTED_SELF_CONTROLS))


# ---- admission (local tier): the retained paced guest build ------------------------------------
def refuses(label, fragment, action):
    try:
        action()
    except ValueError as error:  # the guest tools raise Refusal, a ValueError subclass
        assert fragment in str(error), 'control %s refused for the wrong reason: %s' % (label, error)
        print('CONTROL %s refused: %s' % (label, str(error)[:96]))
        return 1
    raise RuntimeError('Admission accepted incorrect ' + label)


def admission(manifest):
    paced = module('dreamblast_paced_guest', ROOT / 'tools/paced_guest.py')
    common = paced.common
    manifest = absolute(manifest)
    assert manifest.is_file(), 'the retained paced guest build is a prerequisite of this local suite: ' + str(manifest)
    root = paced.workspace(manifest.parent.parent)
    tools = common.workspace('build-phase9')
    original = paced.admit(root, tools, manifest)
    reviewed = paced.fixture()
    start = reviewed['image']['load']
    with tempfile.TemporaryDirectory(prefix='dreamblast-paced-admit-') as scratch:
        work = Path(scratch).resolve()
        shutil.copytree(root / 'guest', work / 'guest')
        copied = work / 'guest/manifest.json'
        assert paced.admit(work, tools, copied) == original, 'the temporary copy must admit before any control'
        image = (work / 'guest/guest.bin').read_bytes()
        listing = (work / 'guest/guest.dis').read_text()
        controls = 0

        def with_manifest(change):
            data = copy.deepcopy(original)
            change(data)
            copied.write_bytes(json.dumps(data).encode())
            try:
                paced.admit(work, tools, copied)
            finally:
                copied.write_bytes(json.dumps(original).encode())

        def with_image(offset, mask):
            changed = bytearray(image)
            changed[offset] ^= mask
            return bytes(changed)

        def changed_image_byte():
            (work / 'guest/guest.bin').write_bytes(with_image(0x20, 0x01))
            try:
                paced.admit(work, tools, copied)
            finally:
                (work / 'guest/guest.bin').write_bytes(image)

        def wrong_vector_symbol():
            with_manifest(lambda data: data['symbols'].__setitem__('_paced_vector', data['symbols']['_paced_vector'] + 4))

        def changed_source_digest():
            with_manifest(lambda data: data['sources'].__setitem__(next(iter(data['sources'])), '0' * 64))

        def rights_authorized():
            with_manifest(lambda data: data['rights'].__setitem__('redistribution', 'authorized'))

        def symlinked_manifest():
            link = work / 'guest/manifest-link.json'
            link.symlink_to(copied)
            try:
                paced.admit(work, tools, link)
            finally:
                link.unlink()

        def duplicate_key():
            text = copied.read_text()
            copied.write_text(text.replace('"schema": 1', '"schema": 1, "schema": 1', 1) if '"schema": 1' in text
                              else text.replace('"schema":1', '"schema":1,"schema":1', 1))
            try:
                paced.admit(work, tools, copied)
            finally:
                copied.write_bytes(json.dumps(original).encode())

        # the manifest file is rewritten compactly once so every control starts from known bytes
        copied.write_bytes(json.dumps(original).encode())
        assert paced.admit(work, tools, copied) == original
        controls += refuses('changed-image-byte', 'identity_mismatch: paced artifact', changed_image_byte)
        controls += refuses('changed-trampoline-word', 'vector trampoline words',
                            lambda: paced.check_image(with_image(0x600, 0x01), listing, reviewed))
        controls += refuses('wrong-vector-symbol', 'identity_mismatch: guest layout', wrong_vector_symbol)
        controls += refuses('changed-sr-literal-word', 'status register word',
                            lambda: paced.check_image(with_image(reviewed['image']['sr_word'] - start, 0x01), listing, reviewed))
        controls += refuses('changed-source-digest', 'identity_mismatch: guest layout', changed_source_digest)
        controls += refuses('symlinked-manifest', 'manifest path', symlinked_manifest)
        controls += refuses('duplicate-manifest-key', 'duplicate key', duplicate_key)
        controls += refuses('rights-authorized', 'profile/rights/runtime', rights_authorized)
        assert paced.admit(work, tools, copied) == original, 'the copy must still admit after the controls'
    assert paced.admit(root, tools, manifest) == original, 'the retained build changed during the controls'
    assert controls == EXPECTED_ADMISSION_CONTROLS, 'ran %d admission controls, expected %d' % (controls, EXPECTED_ADMISSION_CONTROLS)
    print('PASS: paced_guest_admission controls=%d/%d rejected' % (controls, EXPECTED_ADMISSION_CONTROLS))


# ---- cross-assembly (local tier) -----------------------------------------------------------
def disassemble(output):
    words = []
    for line in output.splitlines():
        found = re.fullmatch(r'\s*[0-9a-f]+:\t([0-9a-f]{2}) ([0-9a-f]{2})\s*\t(\S+)\s*(.*)', line)
        if found:
            words.append((int(found.group(2), 16) << 8) | int(found.group(1), 16))
    return words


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
    suite = read_text(ROOT / 'tests/test_paced_state.c', 1048576)
    record = strict_json(bounded(FIXTURES / 'paced_literals.json', 262144))
    guests = {name: [(word, text) for word, _, text in items] for name, items in guest_texts(suite).items()}
    # The manual writes the PC-relative displacement as a longword count; the assembler takes the byte offset from this instruction.
    guests['vector_trampoline_words'] = [(int(item['word'], 16), re.sub(r'@\((\d+),pc\)', lambda m: '.+%d' % (int(m.group(1)) * 4 + 4), item['asm']))
                                         for item in record['trampoline']]
    assert sorted(guests) == ['suite_paced_high_words', 'suite_paced_marker_words', 'suite_paced_slot_words', 'suite_paced_value_words',
                              'vector_trampoline_words'], 'guest inventory'
    total = 0
    observed_by_name = {}
    with tempfile.TemporaryDirectory(prefix='dreamblast-paced-xs-') as temporary:
        for name, items in guests.items():
            source, obj = Path(temporary) / (name + '.s'), Path(temporary) / (name + '.o')
            source.write_text(' .text\n' + ''.join(' %s\n' % text for _, text in items))
            result = artifact.execute([assembler, '-isa=sh4', '-little', '-o', obj, source], timeout=30)
            assert result.returncode == 0, 'sh-elf-as failed on %s: %s' % (name, result.stderr[-400:])
            result = artifact.execute([objdump, '-d', '-z', obj], timeout=30)
            assert result.returncode == 0, 'sh-elf-objdump failed on %s: %s' % (name, result.stdout[-100:] + result.stderr[-400:])
            observed = disassemble(result.stdout)
            compare([word for word, _ in items], observed, name)
            observed_by_name[name] = observed
            total += len(items)
        # controls: a wrong word and a missing tool are rejected, never passed
        name = 'suite_paced_value_words'
        changed = [word for word, _ in guests[name]]
        changed[5] ^= 0x0100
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
    print('PASS: paced_encoding_crosscheck words=%d controls=2/2 rejected' % total)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('admission', 'provenance', 'mutation', 'crosscheck'), required=True)
    parser.add_argument('--manifest', type=Path)
    parser.add_argument('--toolchain', type=Path)
    parser.add_argument('--cc')
    parser.add_argument('--include')
    parser.add_argument('--generated')
    parser.add_argument('--suite')
    parser.add_argument('--core', nargs='+')
    parsed = parser.parse_args()
    if parsed.group == 'provenance':
        provenance()
    elif parsed.group == 'mutation':
        for option in ('cc', 'include', 'generated', 'suite', 'core'):
            assert getattr(parsed, option) is not None, '--%s is required for the mutation group' % option
        mutation_lane(parsed)
    elif parsed.group == 'admission':
        admission(parsed.manifest if parsed.manifest is not None else ROOT / 'build-phase14/guest/manifest.json')
    else:
        assert parsed.toolchain is not None, '--toolchain DIR is required for the crosscheck group'
        crosscheck(parsed.toolchain)
