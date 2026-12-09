"""Admit the exact original scene guest and execute its public snapshot journey."""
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
source_path = root / 'tests/test_scene_framebuffer.c'
encoder_path = root / 'tools/encode_scene_fixture.py'
manifest_path = root / 'tests/fixtures/sh4/scene_framebuffer.json'
REVIEWED_MANIFEST_SHA256 = '334d0fac7b8721ff9cb56f225ccf158e614855d430466c6de5213c0734c6895f'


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


def admit(record, source_bytes, encoder_bytes):
    source_hash = hashlib.sha256(source_bytes).hexdigest()
    encoder_hash = hashlib.sha256(encoder_bytes).hexdigest()
    assert record['source']['path'] == 'tests/test_scene_framebuffer.c'
    assert record['source']['sha256'] == source_hash, 'scene source digest mismatch'
    assert record['encoder']['path'] == 'tools/encode_scene_fixture.py'
    assert record['encoder']['sha256'] == encoder_hash, 'scene encoder digest mismatch'
    assert record['source']['revision'] == 'v1 original scene and PVR setup cases'
    assert record['recipe'] == {
        'encoding': 'Extract explicit UINT16_C(0xNNNN) words from named static uint16_t case_* arrays; serialize each word as two little-endian bytes.',
        'runtime': 'Python 3.9+ standard library for admission and encoding; strict C17 compiler/CMake/CTest for semantic execution.',
        'command': 'python3 -I tools/encode_scene_fixture.py --source tests/test_scene_framebuffer.c --case case_two_page_guest_words --output build/scene-framebuffer.bin',
        'cross_toolchain': 'not used'
    }, 'unsupported scene recipe or runtime'
    assert record['rights'] == {
        'items': [
            {'item': 'original guest source code', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'},
            {'item': 'original guest word data', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'},
            {'item': 'generated scene binary', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'}
        ],
        'external_assets': 'none'
    }, 'scene rights policy changed'
    assert record['profile'] == {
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
    }, 'scene profile prerequisites changed'

    parsed = source_cases(source_bytes.decode('utf-8'))
    expected_ids = {'case_two_page_guest_words', 'case_pvr_setup_words'}
    assert set(parsed) == expected_ids, 'original scene case list changed'
    assert {item['id'] for item in record['cases']} == expected_ids
    assert len(record['cases']) == len(expected_ids)
    for item in record['cases']:
        payload = parsed[item['id']]
        assert item['size'] == len(payload), 'case size mismatch: ' + item['id']
        assert item['sha256'] == hashlib.sha256(payload).hexdigest(), 'case digest mismatch: ' + item['id']

    assert record['expectation'] == {
        'provenance': 'Manual instruction and register arithmetic from the pinned SH-4 manual and KallistiOS source references; pixel coordinates are byte offsets divided by RGB565 stride, and work/source revisions are derived from the original word listing and source-write sequence. No emulator output or scanout implementation was used.',
        'references': [
            'https://www.renesas.com/en/document/mas/sh-4-software-manual',
            'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/pvr/pvr_regs.h',
            'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/video.c'
        ],
        'mode': {'width': 320, 'height': 240, 'stride_bytes': 640, 'format': 'RGB565 little-endian', 'frame_bytes': 153600},
        'pvr_registers': {
            'FB_CFG_1': {'address': '0xa05f8044', 'value': '0x00000005'},
            'FB_CFG_2': {'address': '0xa05f8048', 'value': '0x00000009'},
            'FB_ADDR': {'address': '0xa05f8050', 'page0_values': ['0x00000000', '0x00000000'], 'page1_value': '0x00040000'},
            'FB_SIZE': {'address': '0xa05f805c', 'value': '0x0013bc9f'}
        },
        'instruction_rules': [
            {'rule': 'MOV.L @(disp,PC), DT, non-delayed BF, and MOV.W word encodings/control-flow rules',
             'source': 'https://www.renesas.com/en/document/mas/sh-4-software-manual'},
            {'rule': 'PVR framebuffer register offsets, display enable/pixel-mode fields, framebuffer size, and VRAM aperture',
             'source': 'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/pvr/pvr_regs.h'},
            {'rule': 'KOS 320x240 RGB565 selected mode values and framebuffer page-offset behavior',
             'source': 'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/video.c'}
        ],
        'derivation': {
            'page_work': 'The source listing has 46 words before its loop body; each page fill retires four instructions for each of 320*240 pixels. The guest\'s explicit selector instructions reach the first boundary at 614433 and the next boundary three retired instructions later at 614436.',
            'source_revision': 'Two full 76800-store fills, three guest sentinel stores and five PVR register stores yield 153608 source writes at page0; the next FB_ADDR write advances to 153609 at page1.',
            'pixel_offsets': 'A 320-pixel RGB565 row is 640 bytes. Page0 sentinel offset is 12*640+37*2=7754 (0x1e4a). Page1 sentinel offset is 181*640+299*2=116438 (0x1c6d6).'
        },
        'frames': [
            {'work': 614433, 'source_revision': 153608, 'vram_offset': 0, 'background': '0x1234', 'background_bytes_le': '34 12', 'sentinel': '0xbeef', 'sentinel_bytes_le': 'ef be', 'x': 37, 'y': 12, 'byte_offset': 7754},
            {'work': 614436, 'source_revision': 153609, 'vram_offset': 262144, 'background': '0x5678', 'background_bytes_le': '78 56', 'sentinel': '0xa55a', 'sentinel_bytes_le': '5a a5', 'x': 299, 'y': 181, 'byte_offset': 116438}
        ],
        'source_write_counts': {'page0': 153608, 'page1': 153609}
    }, 'independent scene expectation changed'
    case_by_id = {item['id']: item for item in record['cases']}
    assert record['binary'] == {
        'case': 'case_two_page_guest_words',
        'size': case_by_id['case_two_page_guest_words']['size'],
        'sha256': case_by_id['case_two_page_guest_words']['sha256']
    }, 'generated binary identity differs from its original case'
    assert canonical_digest(record) == REVIEWED_MANIFEST_SHA256, 'reviewed admission record changed'


def reject(record, source_bytes, encoder_bytes, label):
    try:
        admit(record, source_bytes, encoder_bytes)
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


manifest = parse_manifest(read_bounded(manifest_path).decode('utf-8'))
source_bytes = read_bounded(source_path)
encoder_bytes = read_bounded(encoder_path)
admit(manifest, source_bytes, encoder_bytes)

original_json = json.dumps(manifest)
ambiguous_records = (
    '{"rights":{"external_assets":"unreviewed"},' + original_json[1:],
    original_json.replace('"local_use": "original-local-authorized"',
                          '"local_use": "not-authorized", "local_use": "original-local-authorized"', 1),
)
for ambiguous in ambiguous_records:
    assert json.loads(ambiguous) == manifest, 'control must preserve the last-wins canonical object'
    try:
        parse_manifest(ambiguous)
    except ValueError:
        pass
    else:
        raise RuntimeError('Admission accepted contradictory duplicate manifest keys')
for malformed_json in ('[]', '{"value": NaN}', '{"value": Infinity}'):
    try:
        parse_manifest(malformed_json)
    except ValueError:
        pass
    else:
        raise RuntimeError('Admission accepted malformed/non-finite manifest')

for label, mutate in (
    ('missing permission', lambda record: record['rights']['items'].pop()),
    ('redistribution permission', lambda record: record['rights'].__setitem__('redistribution', 'authorized')),
    ('missing item permission', lambda record: record['rights']['items'][1].pop('local_use')),
    ('pending item redistribution', lambda record: record['rights']['items'][2].__setitem__('redistribution', 'authorized')),
    ('source digest', lambda record: record['source'].__setitem__('sha256', '0' * 64)),
    ('encoder digest', lambda record: record['encoder'].__setitem__('sha256', '0' * 64)),
    ('recipe', lambda record: record['recipe'].__setitem__('runtime', 'external toolchain')),
    ('case inventory', lambda record: record['cases'].pop()),
    ('independent expectation', lambda record: record['expectation']['frames'][0].__setitem__('sentinel', '0x7777')),
):
    changed = copy.deepcopy(manifest)
    mutate(changed)
    reject(changed, source_bytes, encoder_bytes, label)
reject(manifest, source_bytes.replace(b'case_two_page_guest_words', b'case_two_page_guest_words_mut', 1), encoder_bytes, 'source bytes')
reject(manifest, source_bytes, encoder_bytes + b'\n', 'encoder bytes')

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
            encoder['main'](['--source', encoder['SOURCE_PATH'], '--case', 'case_two_page_guest_words',
                             '--output', str(refused_output)])
        except SystemExit as error:
            assert error.code == 2
        else:
            raise RuntimeError('Encoder CLI accepted oversized source')
    assert probe.requests == [encoder['MAX_SOURCE_BYTES'] + 1] and not refused_output.exists()

valid_text = source_bytes.decode('utf-8')
for malformed in ('', valid_text.replace('UINT16_C(0xd016)', '0xd016', 1),
                  valid_text.replace('UINT16_C(0xd016)', 'UINT16_C(0x10000)', 1),
                  'static const uint16_t case_empty[] = {};',
                  'static const uint16_t case_duplicate[] = {UINT16_C(0x0001)};\n'
                  'static const uint16_t case_duplicate[] = {UINT16_C(0x0002)};',
                  valid_text + '\nstatic const uint16_t case_unreviewed[] = {UINT16_C(0x0001)};',
                  'static const uint16_t case_oversized[] = {' +
                  ','.join(['UINT16_C(0x0001)'] * 32769) + '};'):
    try:
        encoder['encode_source'](malformed, 'case_two_page_guest_words')
    except ValueError:
        pass
    else:
        raise RuntimeError('Encoder accepted empty or malformed source words')
try:
    encoder['encode_source'](valid_text, 'case_two_page_guest_words;--output=unexpected')
except ValueError:
    pass
else:
    raise RuntimeError('Encoder accepted an unsupported case argument')
try:
    encoder['encode_source'](valid_text, 'case_missing_guest_words')
except ValueError:
    pass
else:
    raise RuntimeError('Encoder accepted a missing case name')

cases = source_cases(valid_text)
assert cases['case_two_page_guest_words'] == encoder['encode_source'](valid_text, 'case_two_page_guest_words')
assert len(cases['case_two_page_guest_words']) == manifest['binary']['size']
assert hashlib.sha256(cases['case_two_page_guest_words']).hexdigest() == manifest['binary']['sha256']
assert manifest['binary']['case'] == 'case_two_page_guest_words'
assert manifest['binary']['size'] == manifest['cases'][0]['size']
assert manifest['binary']['sha256'] == manifest['cases'][0]['sha256']

with tempfile.TemporaryDirectory(prefix='dreamblast-scene-') as temporary:
    output = Path(temporary) / 'scene-framebuffer.bin'
    command = [sys.executable, '-I', str(encoder_path), '--source', 'tests/test_scene_framebuffer.c',
               '--case', manifest['binary']['case'], '--output', str(output)]
    generated = subprocess.run(command, cwd=root, capture_output=True, text=True, timeout=10)
    assert generated.returncode == 0, generated.stdout + generated.stderr
    assert output.read_bytes() == cases['case_two_page_guest_words']
    assert hashlib.sha256(output.read_bytes()).hexdigest() == manifest['binary']['sha256']
    unsupported = subprocess.run(command + ['--unexpected'], cwd=root, capture_output=True,
                                 text=True, timeout=10)
    assert unsupported.returncode != 0
    assert not (Path(temporary) / 'unexpected.bin').exists()
    executable = Path(sys.argv[1]).resolve()
    semantic = subprocess.run([str(executable), '--fixture', str(output)], cwd=root,
                              capture_output=True, text=True, timeout=20)
    assert semantic.returncode == 0, semantic.stdout + semantic.stderr
    assert 'PASS: original guest writes and selects two RGB565 VRAM pages' in semantic.stdout

    wrong = subprocess.run([str(executable), '--fixture', str(output), '--wrong-expectation'], cwd=root,
                           capture_output=True, text=True, timeout=20)
    assert wrong.returncode == 1, wrong.stdout + wrong.stderr
    assert 'pixel-mismatch offset=0x00000000 row=12 column=37 expected=0x7777 actual=0xbeef' in wrong.stderr

    mutant_bytes = bytearray(output.read_bytes())
    mutant_bytes[108:110] = bytes.fromhex('577e')
    mutant = Path(temporary) / 'scene-framebuffer-mutant.bin'
    mutant.write_bytes(mutant_bytes)
    assert hashlib.sha256(mutant.read_bytes()).hexdigest() != manifest['binary']['sha256']
    changed = subprocess.run([str(executable), '--fixture', str(mutant)], cwd=root,
                             capture_output=True, text=True, timeout=20)
    assert changed.returncode == 1, changed.stdout + changed.stderr
    assert 'pixel-mismatch offset=0x00000000 row=12 column=37 expected=0xbeef actual=0x7e57' in changed.stderr
    assert sum(left != right for left, right in zip(output.read_bytes(), mutant.read_bytes())) == 2
    changed_expected = subprocess.run(
        [str(executable), '--fixture', str(mutant), '--mutated-sentinel-expectation'],
        cwd=root, capture_output=True, text=True, timeout=20)
    assert changed_expected.returncode == 0, changed_expected.stdout + changed_expected.stderr
    assert 'PASS: original guest writes and selects two RGB565 VRAM pages' in changed_expected.stdout

print('PASS: scene_provenance; exact source/encoder/recipe/case/expectation/rights admission and generated public snapshot journey')
