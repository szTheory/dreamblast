"""Admit the exact original eight-bar test card and prove its independence."""
import copy
import hashlib
import io
import json
from pathlib import Path
import re
import runpy
import subprocess
import sys
import tempfile
from unittest import mock

if not __debug__:
    raise RuntimeError('Assertions must be enabled')

root = Path(__file__).resolve().parent.parent
source_path = root / 'tests/test_pvr_test_card.c'
encoder_path = root / 'tools/encode_pvr_test_card.py'
manifest_path = root / 'tests/fixtures/sh4/pvr_test_card.json'
spec_path = root / 'tests/fixtures/sh4/test_card_pattern.json'
oracle_path = root / 'tools/test_card_oracle.py'
header_path = root / 'include/dreamblast/dreamblast.h'
REVIEWED_MANIFEST_SHA256 = 'cc1d51dc9a27afef61b8a792de1e5a84304ef76e015ccfdf1b8139f8d00e459a'
HEX64 = re.compile(r'(?<![0-9a-f])[0-9a-f]{64}(?![0-9a-f])')
PROBE_BLOCK = re.compile(r'case_probe_pixels\[\]\s*=\s*\{(.*?)\};', re.DOTALL)
PROBE_TRIPLE = re.compile(r'\{\s*(\d+)U\s*,\s*(\d+)U\s*,\s*UINT16_C\((0x[0-9a-fA-F]{4})\)\s*\}')
HEADER_DEFINE = re.compile(r'^#define[ \t]+(DB_[A-Z0-9_]+)[ \t]+(.+?)[ \t]*$', re.M)
HEADER_UINT = re.compile(r'^UINT32_C\((0x[0-9a-fA-F]+|[0-9]+)\)$')

EXPECTED_RECIPE = {
    'encoding': 'Extract explicit UINT16_C(0xNNNN) words from named static uint16_t case_* arrays; serialize each word as two little-endian bytes.',
    'runtime': 'Python 3.9+ standard library for admission and encoding; strict C17 compiler/CMake/CTest for semantic execution.',
    'command': 'python3 -I tools/encode_pvr_test_card.py --source tests/test_pvr_test_card.c --case case_pvr_test_card_words --output build/pvr-test-card.bin',
    'cross_toolchain': 'not used'
}

EXPECTED_RIGHTS = {
    'items': [
        {'item': 'original guest source code', 'local_use': 'original-local-authorized',
         'redistribution': 'owner-authorized-2026-12-10', 'license': 'Apache-2.0',
         'authorization_date': '2026-12-10', 'reaffirmed_date': '2026-12-11'},
        {'item': 'original guest word data', 'local_use': 'original-local-authorized',
         'redistribution': 'owner-authorized-2026-12-10', 'license': 'Apache-2.0',
         'authorization_date': '2026-12-10', 'reaffirmed_date': '2026-12-11'},
        {'item': 'generated test-card binary', 'local_use': 'original-local-authorized',
         'redistribution': 'owner-authorized-2026-12-10', 'license': 'Apache-2.0',
         'authorization_date': '2026-12-10', 'reaffirmed_date': '2026-12-11',
         'sha256': '50580e9066287ee5f337f7392f0bb1ebd2a8b333280030c7a221590161d07fc1',
         'frame_sha256': '2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e'}
    ],
    'external_assets': 'none'
}

EXPECTED_PROFILE = {
    'id': 'dreamcast-direct-load-scene',
    'ram_base': 2348810240,
    'ram_size': 16777216,
    'vram_base': 2768240640,
    'vram_size': 8388608,
    'image_max': 65536,
    'load': 2348875776,
    'entry': 2348875776,
    'stack': 2365587452,
    'prerequisites': ['direct load; no firmware or boot sequence', 'initial PVR registers are zero']
}

EXPECTED_MODE = {
    'width': 320,
    'height': 240,
    'stride_bytes': 640,
    'format': 'RGB565 little-endian',
    'frame_bytes': 153600
}

EXPECTED_REGISTERS = {
    'FB_CFG_1': {'address': '0xa05f8044', 'value': '0x00000005'},
    'FB_CFG_2': {'address': '0xa05f8048', 'value': '0x00000009'},
    'FB_ADDR': {'address': '0xa05f8050', 'value': '0x00000000'},
    'FB_SIZE': {'address': '0xa05f805c', 'value': '0x0013bc9f'}
}

EXPECTED_INSTRUCTION_RULES = [
    {
        'rule': 'MOV.L @(disp,PC), MOV.L Rm,@Rn, MOV.W Rm,@Rn, ADD #imm, DT, non-delayed BF, BRA and NOP word encodings and control-flow rules',
        'source': 'https://www.renesas.com/en/document/mas/sh-4-software-manual'
    },
    {
        'rule': 'PVR framebuffer register offsets, display enable/pixel-mode fields, framebuffer size, and VRAM aperture',
        'source': 'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/pvr/pvr_regs.h'
    },
    {
        'rule': 'KOS 320x240 RGB565 selected mode values and framebuffer page-offset behavior',
        'source': 'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/video.c'
    }
]

EXPECTED_DERIVATION = {
    'work': 'Each of the eight bars retires three literal loads and a four-instruction loop of 4800 long stores, so 8*(3+4*4800)=153624 instructions; the sentinel retires 3, the four register stores 12 and the BRA/NOP park 2, for 153641. The setup performs no store, so the first framebuffer write is the first fill.',
    'source_revision': '38400 VRAM long stores, one VRAM word sentinel store and four PVR register stores yield 38405 source writes; a shortened fill is visible here even where the expected bytes are zero.',
    'pixel_offsets': 'A 320-pixel RGB565 row is 640 bytes and each bar is 30 rows of 640 bytes. The sentinel byte offset is 239*640+319*2=153598 (0x257fe).'
}

EXPECTED_FRAME = {
    'work': 153641,
    'source_revision': 38405,
    'vram_offset': 0,
    'rows_per_bar': 30,
    'palette': ['0xffff', '0xffe0', '0x07ff', '0x07e0', '0xf81f', '0xf800', '0x001f', '0x0000'],
    'sentinel': '0x7e57',
    'sentinel_bytes_le': '57 7e',
    'x': 319,
    'y': 239,
    'byte_offset': 153598
}


def source_cases(source_text):
    cases = {}
    pattern = r'static const uint16_t (case_[A-Za-z0-9_]+)\[\] = \{([^}]+)\};'
    for name, body in re.findall(pattern, source_text):
        tokens = [token.strip() for token in body.split(',')]
        words = []
        for token in tokens:
            match = re.fullmatch(r'UINT16_C\(0x([0-9a-fA-F]{4})\)', token)
            assert match is not None, 'malformed original word in ' + name
            words.append(int(match.group(1), 16))
        assert name not in cases, 'duplicate source case: ' + name
        assert words, 'empty source case: ' + name
        assert len(words) <= 32768, 'source case exceeds encoder bound: ' + name
        cases[name] = b''.join(word.to_bytes(2, 'little') for word in words)
    return cases


def canonical_digest(record):
    encoded = json.dumps(record, sort_keys=True, separators=(',', ':')).encode()
    return hashlib.sha256(encoded).hexdigest()


def source_constants(source_text):
    work = re.search(r'\bCASE_WORK\s*=\s*([0-9]+)', source_text)
    revision = re.search(r'\bCASE_SOURCE_REVISION\s*=\s*([0-9]+)', source_text)
    assert work is not None and revision is not None, 'test card workpoint constants missing'
    return int(work.group(1)), int(revision.group(1))


def admit(record, source_bytes, encoder_bytes, spec_bytes, oracle_bytes):
    source_hash = hashlib.sha256(source_bytes).hexdigest()
    encoder_hash = hashlib.sha256(encoder_bytes).hexdigest()
    spec_hash = hashlib.sha256(spec_bytes).hexdigest()
    oracle_hash = hashlib.sha256(oracle_bytes).hexdigest()

    assert record['schema'] == 1, 'test card manifest schema changed'
    assert record['fixture_id'] == 'dreamblast-pvr-test-card-v1'
    assert record['source']['path'] == 'tests/test_pvr_test_card.c'
    assert record['source']['sha256'] == source_hash, 'test card source digest mismatch'
    assert record['source']['revision'] == 'v1 original eight-bar test card word listing'
    assert record['encoder']['path'] == 'tools/encode_pvr_test_card.py'
    assert record['encoder']['sha256'] == encoder_hash, 'test card encoder digest mismatch'
    assert record['encoder']['revision'] == 'v1 bounded standard-library explicit-word encoder'
    assert record['recipe'] == EXPECTED_RECIPE, 'unsupported test card recipe or runtime'
    assert record['rights'] == EXPECTED_RIGHTS, 'test card rights policy changed'
    assert record['profile'] == EXPECTED_PROFILE, 'scene profile prerequisites changed'

    source_text = source_bytes.decode('utf-8')
    parsed = source_cases(source_text)
    expected_ids = {'case_pvr_test_card_words'}
    assert set(parsed) == expected_ids, 'original test card case list changed'
    assert len(record['cases']) == 1
    assert {item['id'] for item in record['cases']} == expected_ids
    for item in record['cases']:
        payload = parsed[item['id']]
        assert item['size'] == len(payload), 'case size mismatch: ' + item['id']
        assert item['sha256'] == hashlib.sha256(payload).hexdigest(), 'case digest mismatch: ' + item['id']
    assert record['cases'][0]['role'] == \
        'original eight-bar test card word listing executed by the unchanged scene profile'

    work, revision = source_constants(source_text)
    expectation = record['expectation']
    assert expectation['pattern_spec'] == {
        'path': 'tests/fixtures/sh4/test_card_pattern.json',
        'sha256': spec_hash
    }, 'pattern spec digest mismatch'
    assert expectation['oracle'] == {
        'path': 'tools/test_card_oracle.py',
        'sha256': oracle_hash
    }, 'test card oracle digest mismatch'
    expected_expectation = {
        'provenance': 'Manual instruction and register arithmetic from the pinned SH-4 manual and KallistiOS source references; the eight-bar palette and the sentinel come from the frozen pattern spec; work and source revisions are derived from the original word listing and source-write sequence. No emulator output or scanout implementation was used.',
        'references': [
            'https://www.renesas.com/en/document/mas/sh-4-software-manual',
            'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/pvr/pvr_regs.h',
            'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/video.c'
        ],
        'pattern_spec': {'path': 'tests/fixtures/sh4/test_card_pattern.json', 'sha256': spec_hash},
        'oracle': {'path': 'tools/test_card_oracle.py', 'sha256': oracle_hash},
        'mode': EXPECTED_MODE,
        'pvr_registers': EXPECTED_REGISTERS,
        'instruction_rules': EXPECTED_INSTRUCTION_RULES,
        'derivation': EXPECTED_DERIVATION,
        'frames': [dict(EXPECTED_FRAME, work=work)],
        'source_write_counts': {'frame': revision}
    }
    assert expectation == expected_expectation, 'independent test card expectation changed'
    assert work == 153641 and revision == 38405, 'test card constants differ from the admitted values'

    case = record['cases'][0]
    assert record['binary'] == {
        'case': case['id'],
        'size': case['size'],
        'sha256': case['sha256']
    }, 'generated binary identity differs from its original case'
    assert canonical_digest(record) == REVIEWED_MANIFEST_SHA256, 'reviewed admission record changed'


def reject(record, source_bytes, encoder_bytes, spec_bytes, oracle_bytes, label):
    try:
        admit(record, source_bytes, encoder_bytes, spec_bytes, oracle_bytes)
    except (AssertionError, KeyError, TypeError):
        return
    raise RuntimeError('Admission accepted altered ' + label)


def read_bounded(path, maximum=1024 * 1024):
    with Path(path).open('rb') as stream:
        payload = stream.read(maximum + 1)
    if len(payload) > maximum:
        raise ValueError('Input exceeds the byte bound')
    return payload


def unique_pairs(pairs):
    record = {}
    for key, value in pairs:
        if key in record:
            raise ValueError('Duplicate manifest key: ' + key)
        record[key] = value
    return record


def bad_constant(value):
    raise ValueError('Non-finite manifest number: ' + value)


def parse_manifest(text):
    record = json.loads(text, object_pairs_hook=unique_pairs, parse_constant=bad_constant)
    if not isinstance(record, dict):
        raise ValueError('Manifest must be an object')
    return record


def oracle_forbidden_tokens():
    """Fragment-built so this scanner never matches its own source text."""
    return (
        'tests/test_' + 'pvr_test_card.c',
        'tests/fixtures/sh4/pvr_' + 'test_card.json',
        'pvr-' + 'test-card.bin'
    )


def check_oracle_independence(oracle_text):
    for token in oracle_forbidden_tokens():
        assert token not in oracle_text, 'oracle source names the guest source'
    assert HEX64.search(oracle_text) is None, 'oracle source contains a 64-hex digest'


def check_guest_digest(guest_text):
    assert HEX64.search(guest_text) is None, 'guest source contains a 64-hex digest'


def check_literal_probes(spec, guest_text):
    match = PROBE_BLOCK.search(guest_text)
    assert match is not None, 'palette word missing from the C probe table'
    triples = [(int(x), int(y), word.lower())
               for x, y, word in PROBE_TRIPLE.findall(match.group(1))]
    probe_words = [word for _, _, word in triples]
    spec_words = [bar['word'].lower() for bar in spec['bars']] + [spec['sentinel']['word'].lower()]
    for word in spec_words:
        assert word in probe_words, 'palette word missing from the C probe table'
    for word in probe_words:
        assert word in spec_words, 'probe word missing from the spec'
    expected_probes = expected_probe_xy(spec)
    assert triples == expected_probes, 'probe coordinates differ from the pattern spec'


def expected_probe_xy(spec):
    probes = []
    row = 0
    for bar in spec['bars']:
        probes.append((0, row, bar['word'].lower()))
        row += bar['rows']
    sentinel = spec['sentinel']
    probes.append((sentinel['x'], sentinel['y'], sentinel['word'].lower()))
    return probes


def header_defines(header_text):
    defines = {}
    for name, value in HEADER_DEFINE.findall(header_text):
        defines[name] = value.strip()
    return defines


def header_uint(defines, name):
    value = defines.get(name)
    match = HEADER_UINT.fullmatch(value) if value is not None else None
    assert match is not None, 'public header constant missing or not a UINT32_C: ' + name
    return int(match.group(1), 0)


def header_register(defines, name):
    value = defines.get(name)
    assert value is not None, 'public header constant missing: ' + name
    if value.startswith('(') and value.endswith(')'):
        value = value[1:-1]
    total = 0
    for term in value.split('+'):
        term = term.strip()
        if term in defines:
            total += header_uint(defines, term)
        else:
            match = HEADER_UINT.fullmatch(term)
            assert match is not None, 'public header expression is unsupported: ' + name
            total += int(match.group(1), 0)
    return total


def check_header_contract(profile, registers, header_text):
    defines = header_defines(header_text)
    assert profile['id'] == defines.get('DB_SCENE_PROFILE_ID', '').strip('"'), \
        'manifest profile id differs from the public header'
    for key, name in (('ram_base', 'DB_SCENE_RAM_BASE'), ('ram_size', 'DB_SCENE_RAM_SIZE'),
                      ('vram_base', 'DB_SCENE_VRAM_BASE'), ('vram_size', 'DB_SCENE_VRAM_SIZE'),
                      ('image_max', 'DB_SCENE_IMAGE_MAX'), ('load', 'DB_SCENE_ENTRY'),
                      ('entry', 'DB_SCENE_ENTRY'), ('stack', 'DB_SCENE_STACK')):
        assert profile[key] == header_uint(defines, name), \
            'manifest profile %s differs from %s' % (key, name)
    for key, name in (('FB_CFG_1', 'DB_PVR_FB_CFG_1'), ('FB_CFG_2', 'DB_PVR_FB_CFG_2'),
                      ('FB_ADDR', 'DB_PVR_FB_ADDR'), ('FB_SIZE', 'DB_PVR_FB_SIZE')):
        assert int(registers[key]['address'], 16) == header_register(defines, name), \
            'manifest register %s differs from %s' % (key, name)


def first_commit(path):
    result = subprocess.run(['git', 'log', '--diff-filter=A', '--format=%H', '--', path],
                            cwd=root, capture_output=True, text=True, check=False)
    assert result.returncode == 0, 'ancestry-unavailable: git log failed for ' + path
    commits = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    assert commits, 'ancestry-unavailable: no adding commit for ' + path
    return commits[-1]


def is_ancestor(older, newer):
    result = subprocess.run(['git', 'merge-base', '--is-ancestor', older, newer],
                            cwd=root, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            check=False)
    return result.returncode == 0


def freeze_order_commits():
    try:
        return (first_commit('tests/fixtures/sh4/test_card_pattern.json'),
                first_commit('tests/test_pvr_test_card.c'))
    except OSError as error:
        raise AssertionError('ancestry-unavailable: git with history is required for the '
                             'freeze-order control: ' + str(error)) from error


def check_freeze_order(commits):
    spec_commit, guest_commit = commits
    assert spec_commit != guest_commit, 'spec and guest were added in the same commit; freeze order is unproven'
    assert is_ancestor(spec_commit, guest_commit), 'spec commit does not precede the guest commit'


manifest = parse_manifest(read_bounded(manifest_path).decode('utf-8'))
source_bytes = read_bounded(source_path)
encoder_bytes = read_bounded(encoder_path)
spec_bytes = read_bounded(spec_path)
oracle_bytes = read_bounded(oracle_path)
admit(manifest, source_bytes, encoder_bytes, spec_bytes, oracle_bytes)

# Independence guards against the live artifacts.
guest_text = source_bytes.decode('utf-8')
spec = parse_manifest(spec_bytes.decode('utf-8'))
check_oracle_independence(oracle_bytes.decode('utf-8'))
check_guest_digest(guest_text)
check_literal_probes(spec, guest_text)
header_text = read_bounded(header_path).decode('utf-8')
check_header_contract(manifest['profile'], manifest['expectation']['pvr_registers'], header_text)
commits = freeze_order_commits()
check_freeze_order(commits)

controls = []

for label, mutate in (
    ('source-digest', lambda record: record['source'].__setitem__('sha256', '0' * 64)),
    ('encoder-digest', lambda record: record['encoder'].__setitem__('sha256', '0' * 64)),
    ('case-digest', lambda record: record['cases'][0].__setitem__('sha256', '0' * 64)),
    ('rights', lambda record: record['rights']['items'][2].__setitem__('redistribution', 'authorized')),
):
    changed = copy.deepcopy(manifest)
    mutate(changed)
    try:
        admit(changed, source_bytes, encoder_bytes, spec_bytes, oracle_bytes)
    except AssertionError as error:
        controls.append((label, str(error)))
    else:
        raise RuntimeError('Admission accepted altered ' + label)

# A changed spec file must fail the pinned pattern-spec digest, not later checks.
try:
    admit(manifest, source_bytes, encoder_bytes, spec_bytes + b'\n', oracle_bytes)
except AssertionError as error:
    controls.append(('spec-digest', str(error)))
else:
    raise RuntimeError('Admission accepted altered spec bytes')

changed = copy.deepcopy(manifest)
changed['expectation']['frames'][0]['sentinel'] = '0x7777'
try:
    admit(changed, source_bytes, encoder_bytes, spec_bytes, oracle_bytes)
except AssertionError as error:
    controls.append(('expectation', str(error)))
else:
    raise RuntimeError('Admission accepted altered independent expectation')

for label, mutate in (
    ('missing rights item', lambda record: record['rights']['items'].pop()),
    ('recipe', lambda record: record['recipe'].__setitem__('runtime', 'external toolchain')),
    ('case inventory', lambda record: record['cases'][0].__setitem__('id', 'case_unreviewed')),
    ('binary identity', lambda record: record['binary'].__setitem__('size', 0)),
    ('profile', lambda record: record['profile'].__setitem__('image_max', 1)),
):
    changed = copy.deepcopy(manifest)
    mutate(changed)
    reject(changed, source_bytes, encoder_bytes, spec_bytes, oracle_bytes, label)
reject(manifest, source_bytes.replace(b'case_pvr_test_card_words', b'case_pvr_test_card_words_mut', 1),
       encoder_bytes, spec_bytes, oracle_bytes, 'source bytes')
reject(manifest, source_bytes, encoder_bytes + b'\n', spec_bytes, oracle_bytes, 'encoder bytes')
reject(manifest, source_bytes, encoder_bytes, spec_bytes + b'\n', oracle_bytes, 'spec bytes')
reject(manifest, source_bytes, encoder_bytes, spec_bytes, oracle_bytes + b'\n', 'oracle bytes')

# The oracle independence scan must refuse a synthetic cross-reference.
try:
    check_oracle_independence('the frame generator reads tests/test_' + 'pvr_test_card.c')
except AssertionError as error:
    controls.append(('oracle-reference', str(error)))
else:
    raise RuntimeError('Oracle independence scan accepted a guest-source reference')

# The guest digest scan must refuse a synthetic 64-hex literal.
try:
    check_guest_digest('/* ' + '0' * 64 + ' */')
except AssertionError as error:
    controls.append(('guest-digest-literal', str(error)))
else:
    raise RuntimeError('Guest digest scan accepted a 64-hex literal')

# The literal probe check must refuse a probe table missing a palette word.
try:
    check_literal_probes(spec, 'case_probe_pixels[] = {\n'
        '{0U, 0U, UINT16_C(0xffff)}\n};')
except AssertionError as error:
    controls.append(('literal-probe', str(error)))
else:
    raise RuntimeError('Literal probe check accepted a missing palette word')

# The probe check must refuse a probe coordinate that differs from the spec.
altered_spec = copy.deepcopy(spec)
altered_spec['bars'][0]['rows'] = 31
try:
    check_literal_probes(altered_spec, guest_text)
except AssertionError as error:
    controls.append(('probe-coordinates', str(error)))
else:
    raise RuntimeError('Probe check accepted altered bar rows')

# The header contract must refuse a profile value that differs from the public header.
altered_header = header_text.replace('DB_SCENE_RAM_SIZE UINT32_C(0x01000000)',
                                     'DB_SCENE_RAM_SIZE UINT32_C(0x02000000)', 1)
assert altered_header != header_text
try:
    check_header_contract(manifest['profile'], manifest['expectation']['pvr_registers'],
                          altered_header)
except AssertionError as error:
    controls.append(('header-profile', str(error)))
else:
    raise RuntimeError('Header contract accepted an altered profile value')

# The freeze-order check must refuse the reversed ancestry.
spec_commit, guest_commit = commits
try:
    assert is_ancestor(guest_commit, spec_commit), 'spec commit does not precede the guest commit'
except AssertionError as error:
    controls.append(('freeze-order', str(error)))
else:
    raise RuntimeError('Freeze-order check accepted reversed ancestry')

# Strict parsing controls. The recorded control lines use the exact wording
# this suite prints for Plan 28-04's ledger.
for label, text, expected, recorded in (
    ('duplicate-key', '{"schema": 1, "schema": 1}',
     'Duplicate manifest key: schema', 'duplicate manifest key: schema'),
    ('non-finite', '{"value": NaN}',
     'Non-finite manifest number: NaN', 'non-finite manifest number: NaN')
):
    try:
        parse_manifest(text)
    except ValueError as error:
        assert expected in str(error), str(error)
        controls.append((label, recorded))
    else:
        raise RuntimeError('Admission accepted malformed ' + label)
for malformed_json in ('[]', '{"value": Infinity}', '{"value": -Infinity}'):
    try:
        parse_manifest(malformed_json)
    except ValueError:
        pass
    else:
        raise RuntimeError('Admission accepted malformed/non-finite manifest')

encoder = runpy.run_path(str(encoder_path))


class ReadProbe(io.BytesIO):
    def __init__(self):
        super().__init__(b'x' * (encoder['MAX_SOURCE_BYTES'] + 1))
        self.requests = []

    def read(self, size=-1):
        self.requests.append(size)
        assert size == encoder['MAX_SOURCE_BYTES'] + 1, 'unbounded file read before refusal'
        return super().read(size)


for reader in (read_bounded, encoder['read_bounded']):
    probe = ReadProbe()
    with mock.patch.object(Path, 'open', return_value=probe):
        try:
            reader(source_path)
        except ValueError:
            pass
        else:
            raise RuntimeError('Oversized fixture input accepted')
    assert probe.requests == [encoder['MAX_SOURCE_BYTES'] + 1]

with tempfile.TemporaryDirectory() as bounded_temporary:
    refused_output = Path(bounded_temporary) / 'refused.bin'
    probe = ReadProbe()
    with mock.patch.object(Path, 'open', return_value=probe):
        try:
            encoder['main'](['--source', encoder['SOURCE_PATH'], '--case', 'case_pvr_test_card_words',
                             '--output', str(refused_output)])
        except SystemExit as error:
            assert error.code == 2
        else:
            raise RuntimeError('Encoder CLI accepted oversized source')
    assert probe.requests == [encoder['MAX_SOURCE_BYTES'] + 1] and not refused_output.exists()

valid_text = guest_text
for malformed in ('', valid_text.replace('UINT16_C(0xd124)', '0xd124', 1),
                  valid_text.replace('UINT16_C(0xd124)', 'UINT16_C(0x10000)', 1),
                  'static const uint16_t case_empty[] = {};',
                  'static const uint16_t case_duplicate[] = {UINT16_C(0x0001)};\n'
                  'static const uint16_t case_duplicate[] = {UINT16_C(0x0002)};',
                  valid_text + '\nstatic const uint16_t case_unreviewed[] = {UINT16_C(0x0001)};',
                  'static const uint16_t case_oversized[] = {' +
                  ','.join(['UINT16_C(0x0001)'] * 32769) + '};'):
    try:
        encoder['encode_source'](malformed, 'case_pvr_test_card_words')
    except ValueError:
        pass
    else:
        raise RuntimeError('Encoder accepted empty or malformed source words')
for unsupported_case in ('case_pvr_test_card_words;--output=unexpected', 'case_missing_guest_words'):
    try:
        encoder['encode_source'](valid_text, unsupported_case)
    except ValueError:
        pass
    else:
        raise RuntimeError('Encoder accepted an unsupported case argument')

cases = source_cases(valid_text)
assert cases['case_pvr_test_card_words'] == encoder['encode_source'](valid_text, 'case_pvr_test_card_words')
assert len(cases['case_pvr_test_card_words']) == manifest['binary']['size']
assert hashlib.sha256(cases['case_pvr_test_card_words']).hexdigest() == manifest['binary']['sha256']
assert manifest['binary']['case'] == 'case_pvr_test_card_words'
assert manifest['binary']['size'] == manifest['cases'][0]['size']
assert manifest['binary']['sha256'] == manifest['cases'][0]['sha256']

with tempfile.TemporaryDirectory(prefix='dreamblast-test-card-') as temporary:
    output = Path(temporary) / 'pvr-test-card.bin'
    command = [sys.executable, '-I', str(encoder_path), '--source', 'tests/test_pvr_test_card.c',
               '--case', manifest['binary']['case'], '--output', str(output)]
    generated = subprocess.run(command, cwd=root, capture_output=True, text=True, timeout=10)
    assert generated.returncode == 0, generated.stdout + generated.stderr
    assert output.read_bytes() == cases['case_pvr_test_card_words']
    assert hashlib.sha256(output.read_bytes()).hexdigest() == manifest['binary']['sha256']
    unsupported = subprocess.run(command + ['--unexpected'], cwd=root, capture_output=True,
                                 text=True, timeout=10)
    assert unsupported.returncode != 0
    assert not (Path(temporary) / 'unexpected.bin').exists()
    wrong_source = subprocess.run(command[:4] + ['tests/test_scene_framebuffer.c'] + command[5:],
                                  cwd=root, capture_output=True, text=True, timeout=10)
    assert wrong_source.returncode != 0

    oracle_output = Path(temporary) / 'test-card-oracle.bin'
    oracle_command = [sys.executable, '-I', str(oracle_path), '--spec', 'tests/fixtures/sh4/test_card_pattern.json',
                      '--output', str(oracle_output)]
    oracle_run = subprocess.run(oracle_command, cwd=root, capture_output=True, text=True, timeout=10)
    assert oracle_run.returncode == 0, oracle_run.stdout + oracle_run.stderr
    oracle_frame = oracle_output.read_bytes()
    assert len(oracle_frame) == 153600
    assert oracle_frame[0:2] == bytes.fromhex('ffff')
    sentinel_at = 239 * 640 + 319 * 2
    assert oracle_frame[sentinel_at:sentinel_at + 2] == bytes.fromhex('577e')

    malformed_spec = Path(temporary) / 'malformed-spec.json'
    malformed_spec.write_text('{"schema": 1, "schema": 1}', encoding='utf-8')
    refused_oracle = Path(temporary) / 'refused-oracle.bin'
    refused = subprocess.run([sys.executable, '-I', str(oracle_path), '--spec', str(malformed_spec),
                              '--output', str(refused_oracle)], cwd=root, capture_output=True,
                             text=True, timeout=10)
    assert refused.returncode != 0
    assert not refused_oracle.exists()

for label, message in controls:
    print('CONTROL ' + label + ' refused: ' + message)
print('PASS: pvr_test_card_provenance; exact source/encoder/recipe/case/spec/rights admission, independence guards and malformed-input refusals')
