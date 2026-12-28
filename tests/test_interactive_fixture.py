"""Strictly admit and execute the original interactive guest binary."""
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
source_path = root / 'tests/test_interactive_devices.c'
encoder_path = root / 'tools/encode_interactive_fixture.py'
manifest_path = root / 'tests/fixtures/sh4/interactive.json'
REVIEWED_MANIFEST_SHA256 = '98838e178e7353dad512f5b19503a2f0a07bed6bd5efc96bbe3207e9652bc1ae'


def source_cases(source_text):
    heads = list(re.finditer(
        r'static\s+const\s+uint16_t\s+(case_[A-Za-z0-9_]+)\s*\[\]\s*=', source_text))
    arrays = list(re.finditer(
        r'static\s+const\s+uint16_t\s+(case_[A-Za-z0-9_]+)\s*\[\]\s*=\s*\{([^}]*)\}\s*;',
        source_text, re.DOTALL))
    assert len(heads) == len(arrays), 'malformed or unterminated original case array'
    cases = {}
    for match in arrays:
        name, body = match.groups()
        assert name not in cases, 'duplicate source case: ' + name
        tokens = [token.strip() for token in body.split(',')]
        if tokens and not tokens[-1]:
            tokens.pop()
        assert tokens and all(tokens), 'empty source case: ' + name
        words = []
        for token in tokens:
            word = re.fullmatch(r'UINT16_C\(0x([0-9a-fA-F]{4})\)', token)
            assert word is not None, 'malformed original word in ' + name
            words.append(int(word.group(1), 16))
        assert len(words) <= 32768, 'source case exceeds 32768 words'
        cases[name] = b''.join(word.to_bytes(2, 'little') for word in words)
    assert set(cases) == {'case_interactive_guest_words'}, 'interactive source case inventory changed'
    return cases


def canonical_digest(record):
    encoded = json.dumps(record, sort_keys=True, separators=(',', ':')).encode('utf-8')
    return hashlib.sha256(encoded).hexdigest()


def expected_record(source_bytes, encoder_bytes):
    source_text = source_bytes.decode('utf-8', errors='strict')
    cases = source_cases(source_text)
    case_id = 'case_interactive_guest_words'
    payload = cases[case_id]
    case_hash = hashlib.sha256(payload).hexdigest()
    return {
        'schema': 1,
        'fixture': 'interactive',
        'source': {
            'path': 'tests/test_interactive_devices.c',
            'revision': 'v1 original Maple-to-VRAM-and-PCM guest word listing',
            'sha256': hashlib.sha256(source_bytes).hexdigest()
        },
        'encoder': {
            'path': 'tools/encode_interactive_fixture.py',
            'sha256': hashlib.sha256(encoder_bytes).hexdigest()
        },
        'recipe': {
            'encoding': 'Extract only explicit UINT16_C(0xNNNN) words from the named static uint16_t case_interactive_guest_words array; serialize each word as two little-endian bytes.',
            'runtime': 'Python 3.9+ standard library for bounded admission and encoding; strict C17 compiler/CMake/CTest for guest execution.',
            'command': 'python3 -I tools/encode_interactive_fixture.py --source tests/test_interactive_devices.c --case case_interactive_guest_words --output build/interactive.bin',
            'cross_toolchain': 'not used'
        },
        'toolchain': {
            'python_minimum': '3.9',
            'cmake_minimum': '3.26',
            'c_standard': 'C17, extensions disabled, strict warnings',
            'sh4_cross_toolchain': 'not used'
        },
        'rights': {
            'items': [
                {'item': 'original guest source code', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'},
                {'item': 'original guest word data', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'},
                {'item': 'original waveform and PCM sample data', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'},
                {'item': 'generated interactive binary', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'},
                {'item': 'independent expectation data', 'local_use': 'original-local-authorized', 'redistribution': 'not-authorized-pending-owner-decision'}
            ],
            'external_assets': 'none'
        },
        'profile': {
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
        },
        'cases': [{'id': case_id, 'size': len(payload), 'sha256': case_hash}],
        'binary': {'case': case_id, 'size': len(payload), 'sha256': case_hash},
        'expectation': {
            'provenance': 'Packet bytes are source-checked Maple protocol fields and input conversion. Workpoints, register writes, tile stores and waveform words are derived from the original SH-4 listing and the selected public register maps. RGB565 bytes and signed PCM16 little-endian samples are calculated from literal values; no emulator output or host rendering/audio path supplied an expected value.',
            'references': [
                'https://www.renesas.com/en/document/mas/sh-4-software-manual',
                'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple.h',
                'https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/sound/arm/aica.c',
                'https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/maple/maple_devs.cpp',
                'https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/aica/sgc_if.cpp',
                'https://github.com/mamedev/mame/blob/7fda042a7c8424fcbce57d070d0c844e65e0635e/src/devices/sound/aica.cpp'
            ],
            'input': {
                'maple_registers': {'MDSTAR': '0xa05f6c04', 'MDTSEL': '0xa05f6c10', 'MDEN': '0xa05f6c14', 'MDST': '0xa05f6c18'},
                'descriptor_words': ['0x80000001', '0x0c800000', '0x01002009', '0x01000000'],
                'request_address_physical': '0x0c700000',
                'response_address_p1': '0x8c800000',
                'neutral_packet': '08 00 20 03 00 00 00 01 ff ff 00 00 80 80 80 80',
                'button_a_packet': '08 00 20 03 00 00 00 01 fb ff 00 00 80 80 80 80',
                'input_effect': 'The guest tests the active-low A bit after GETCOND; input submission alone writes no guest memory.'
            },
            'framebuffer': {
                'width': 320,
                'height': 240,
                'stride_bytes': 640,
                'format': 'RGB565 little-endian',
                'frame_bytes': 153600,
                'background_rgb565': '0x0000',
                'tile': {'x': 64, 'y': 64, 'width': 16, 'height': 16, 'neutral_rgb565': '0x07e0', 'pressed_rgb565': '0xf800'},
                'expected_full_frame': 'Every pixel outside [64,80) x [64,80) is 0x0000; all 256 pixels in that tile equal the input-selected literal color.',
                'journey': [
                    {'input': 'neutral', 'work': 1597, 'source_revision': 260, 'tile_rgb565': '0x07e0', 'tile_bytes_le': 'e0 07'},
                    {'input': 'A pressed', 'work': 2698, 'source_revision': 516, 'tile_rgb565': '0xf800', 'tile_bytes_le': '00 f8'}
                ],
                'derivation': 'The guest executes 496 setup instructions, then 1101 instructions per Maple poll and tile update. Four initial PVR register writes plus 256 guest tile stores produce source revision 260; the next 256 tile stores produce 516. The framebuffer is a full copied 320x240 image, with zero-initialized pixels outside the guest-written tile.'
            },
            'audio': {
                'sample_rate': 44100,
                'format': 'PCM16_LE',
                'channels': 2,
                'sample_position_unit': 'stereo sample frames',
                'sound_ram_address': '0xa0800100',
                'waveform': {'samples': 100, 'positive': 2048, 'negative': -2048, 'period_hz': 441, 'positive_bytes_le': '00 08', 'negative_bytes_le': '00 f8'},
                'registers': {'slot': 0, 'SA': '0x00000100', 'LSA': 0, 'LEA': 100, 'LPCTL': 1, 'OCT_FNS': '0x0000', 'AR': 31, 'D1R': 0, 'D2R': 0, 'KRS': 15, 'DL': 0, 'RR': 31, 'Q': 4, 'FLV0_to_FLV4': '0x1fff', 'TL_candidates': 0, 'DISDL': 15, 'DIPAN': 0, 'MVOL': 15},
                'journey': [
                    {'input': 'neutral', 'frames': 4, 'start_sample': 0, 'end_sample': 4, 'direct_send': 0, 'pcm': 'all stereo bytes are zero'},
                    {'input': 'A pressed', 'frames': 204, 'start_sample': 4, 'end_sample': 208, 'direct_send': 15, 'pcm': 'samples 4..49 are +2048; 50..99 are -2048; the 100-sample period repeats'}
                ],
                'derivation': 'The guest writes signed sample words 0x0800 and 0xf800 as +2048 and -2048. Center pan duplicates each sample to left/right at unity. The 100-sample loop at 44100 frames per second is 441 Hz. Caller sample advancement remains independent of guest work.'
            },
            'operations': ['copy original binary into db_load', 'submit neutral input', 'run to work 1597 and copy the full framebuffer', 'advance 4 audio frames at sample position 0', 'submit A input', 'run to work 2698 and copy the full framebuffer', 'advance 204 audio frames at sample position 4']
        }
    }


def assert_exact(actual, expected, path='record'):
    if isinstance(expected, dict):
        assert type(actual) is dict and set(actual) == set(expected), path + ' fields changed'
        for key, value in expected.items():
            assert_exact(actual[key], value, path + '.' + key)
    elif isinstance(expected, list):
        assert type(actual) is list and len(actual) == len(expected), path + ' list changed'
        for index, value in enumerate(expected):
            assert_exact(actual[index], value, '{}[{}]'.format(path, index))
    else:
        assert type(actual) is type(expected) and actual == expected, path + ' value or type changed'


def admit(record, source_bytes, encoder_bytes):
    expected = expected_record(source_bytes, encoder_bytes)
    assert_exact(record, expected)
    assert canonical_digest(record) == REVIEWED_MANIFEST_SHA256, 'reviewed interactive manifest changed'


def reject(record, source_bytes, encoder_bytes, label):
    try:
        admit(record, source_bytes, encoder_bytes)
    except (AssertionError, KeyError, TypeError, UnicodeError, ValueError):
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
    if type(record) is not dict:
        raise ValueError('Manifest must be an object')
    return record


manifest_bytes = read_bounded(manifest_path)
manifest = parse_manifest(manifest_bytes.decode('utf-8', errors='strict'))
source_bytes = read_bounded(source_path)
encoder_bytes = read_bounded(encoder_path)
cases = source_cases(source_bytes.decode('utf-8', errors='strict'))
case_id = 'case_interactive_guest_words'
original = cases[case_id]

original_json = json.dumps(manifest, separators=(',', ':'))
ambiguous = (
    '{"fixture":"contradiction",' + original_json[1:],
    original_json.replace('"redistribution":"not-authorized-pending-owner-decision"',
                          '"redistribution":"authorized","redistribution":"not-authorized-pending-owner-decision"', 1)
)
for text in ambiguous:
    assert json.loads(text) == manifest, 'duplicate-key control must preserve the last-wins object'
    try:
        parse_manifest(text)
    except ValueError:
        pass
    else:
        raise RuntimeError('Admission accepted a duplicate manifest key')
for text in ('[]', '{"value":NaN}', '{"value":Infinity}', '{"value":-Infinity}'):
    try:
        parse_manifest(text)
    except ValueError:
        pass
    else:
        raise RuntimeError('Admission accepted a non-object or non-finite manifest')

admit(manifest, source_bytes, encoder_bytes)

for label, mutate in (
    ('missing field', lambda record: record.pop('fixture')),
    ('extra field', lambda record: record.__setitem__('redistribute', True)),
    ('boolean number', lambda record: record['profile'].__setitem__('image_max', True)),
    ('source digest', lambda record: record['source'].__setitem__('sha256', '0' * 64)),
    ('encoder digest', lambda record: record['encoder'].__setitem__('sha256', '0' * 64)),
    ('recipe', lambda record: record['recipe'].__setitem__('cross_toolchain', 'used')),
    ('toolchain version', lambda record: record['toolchain'].__setitem__('python_minimum', '3.8')),
    ('case inventory', lambda record: record['cases'].append(copy.deepcopy(record['cases'][0]))),
    ('binary identity', lambda record: record['binary'].__setitem__('size', 1)),
    ('expectation', lambda record: record['expectation']['framebuffer']['journey'][1].__setitem__('work', 1)),
    ('rights', lambda record: record['rights']['items'][3].__setitem__('redistribution', 'authorized')),
):
    changed = copy.deepcopy(manifest)
    mutate(changed)
    reject(changed, source_bytes, encoder_bytes, label)
reject(manifest, source_bytes.replace(b'case_interactive_guest_words', b'case_interactive_guest_words_mut', 1),
       encoder_bytes, 'source bytes')
reject(manifest, source_bytes, encoder_bytes + b'\n', 'encoder bytes')

encoder = runpy.run_path(str(encoder_path))


class ReadProbe(io.BytesIO):
    def __init__(self, maximum):
        super().__init__(b'x' * (maximum + 1))
        self.requests = []
        self.maximum = maximum

    def read(self, size=-1):
        self.requests.append(size)
        assert size == self.maximum + 1, 'unbounded fixture read before refusal'
        return super().read(size)


for reader, maximum in ((read_bounded, 1024 * 1024),
                        (encoder['read_bounded'], encoder['MAX_SOURCE_BYTES'])):
    probe = ReadProbe(maximum)
    with mock.patch.object(Path, 'open', return_value=probe):
        try:
            reader(source_path)
        except ValueError:
            pass
        else:
            raise RuntimeError('Oversized fixture input accepted')
    assert probe.requests == [maximum + 1]

binary_probe = ReadProbe(encoder['MAX_IMAGE_BYTES'])
with mock.patch.object(Path, 'open', return_value=binary_probe):
    try:
        read_bounded(manifest_path, encoder['MAX_IMAGE_BYTES'])
    except ValueError:
        pass
    else:
        raise RuntimeError('Oversized generated binary accepted')
assert binary_probe.requests == [encoder['MAX_IMAGE_BYTES'] + 1]

with tempfile.TemporaryDirectory(prefix='dreamblast-interactive-') as temporary:
    temporary = Path(temporary)
    refused = temporary / 'refused.bin'
    probe = ReadProbe(encoder['MAX_SOURCE_BYTES'])
    with mock.patch.object(Path, 'open', return_value=probe), mock.patch('sys.stderr', new_callable=io.StringIO):
        try:
            encoder['main'](['--source', encoder['SOURCE_PATH'], '--case', case_id,
                             '--output', str(refused)])
        except SystemExit as error:
            assert error.code == 2
        else:
            raise RuntimeError('Encoder CLI accepted oversized source input')
    assert probe.requests == [encoder['MAX_SOURCE_BYTES'] + 1] and not refused.exists()

    invalid_utf8 = temporary / 'invalid-utf8.bin'
    with mock.patch.object(Path, 'open', return_value=io.BytesIO(b'\xff')), \
            mock.patch('sys.stderr', new_callable=io.StringIO):
        try:
            encoder['main'](['--source', encoder['SOURCE_PATH'], '--case', case_id,
                             '--output', str(invalid_utf8)])
        except SystemExit as error:
            assert error.code == 2
        else:
            raise RuntimeError('Encoder CLI accepted invalid UTF-8')
    assert not invalid_utf8.exists()

valid_text = source_bytes.decode('utf-8', errors='strict')
for malformed in (
    '',
    valid_text.replace('UINT16_C(0xd040)', '0xd040', 1),
    valid_text.replace('UINT16_C(0xd040)', 'UINT16_C(0x10000)', 1),
    valid_text.replace('static const uint16_t case_interactive_guest_words',
                       'static uint16_t case_interactive_guest_words', 1),
    'static const uint16_t case_interactive_guest_words[] = {};',
    valid_text + '\nstatic const uint16_t case_interactive_guest_words[] = {UINT16_C(0x0001)};',
    valid_text + '\nstatic const uint16_t case_extra_words[] = {UINT16_C(0x0001)};',
    'static const uint16_t case_interactive_guest_words[] = {' +
    ','.join(['UINT16_C(0x0001)'] * 32769) + '};'
):
    try:
        encoder['encode_source'](malformed, case_id)
    except ValueError:
        pass
    else:
        raise RuntimeError('Encoder accepted malformed or unreviewed source words')
for unsupported in ('case_missing_words', case_id + ';--output=unexpected'):
    try:
        encoder['encode_source'](valid_text, unsupported)
    except ValueError:
        pass
    else:
        raise RuntimeError('Encoder accepted an unsupported case argument')
try:
    encoder['encode_source'](' ' * (encoder['MAX_SOURCE_BYTES'] + 1), case_id)
except ValueError:
    pass
else:
    raise RuntimeError('Encoder accepted oversized source text')

with tempfile.TemporaryDirectory(prefix='dreamblast-interactive-encode-') as temporary:
    temporary = Path(temporary)
    output = Path(temporary) / 'interactive.bin'
    command = [sys.executable, '-I', str(encoder_path), '--source',
               'tests/test_interactive_devices.c', '--case', case_id, '--output', str(output)]
    generated = subprocess.run(command, cwd=root, capture_output=True, text=True, timeout=10)
    assert generated.returncode == 0, generated.stdout + generated.stderr
    generated_bytes = read_bounded(output, encoder['MAX_IMAGE_BYTES'])
    assert generated_bytes == original, 'encoder output differs from independent explicit-word parse'
    assert hashlib.sha256(generated_bytes).hexdigest() == manifest['binary']['sha256']
    rejected_output = temporary / 'unknown-argument.bin'
    rejected_command = command[:-1] + [str(rejected_output)]
    rejected = subprocess.run(rejected_command + ['--unexpected'], cwd=root, capture_output=True,
                              text=True, timeout=10)
    assert rejected.returncode == 2, rejected.stdout + rejected.stderr
    assert not rejected_output.exists(), 'a refused CLI call must not create output'

    wrong_source_output = temporary / 'wrong-source.bin'
    wrong_source_command = command.copy()
    wrong_source_command[wrong_source_command.index('--source') + 1] = 'tests/test_scene_framebuffer.c'
    wrong_source_command[wrong_source_command.index('--output') + 1] = str(wrong_source_output)
    wrong_source = subprocess.run(wrong_source_command, cwd=root, capture_output=True,
                                  text=True, timeout=10)
    assert wrong_source.returncode == 2 and not wrong_source_output.exists(), \
        wrong_source.stdout + wrong_source.stderr

    executable = Path(sys.argv[1]).resolve()

    def run_guest(binary, *controls):
        path = temporary / ('guest-' + str(len(list(temporary.glob('guest-*.bin')))) + '.bin')
        path.write_bytes(binary)
        return subprocess.run([str(executable), '--fixture', str(path), *controls], cwd=root,
                              capture_output=True, text=True, timeout=20)

    def expect_success(result, label):
        assert result.returncode == 0, label + ': ' + result.stdout + result.stderr
        assert 'PASS: original guest receives Maple GETCOND and drives VRAM plus PCM through separate APIs' in result.stdout

    def expect_failure(result, reason, label):
        assert result.returncode == 1, label + ': ' + result.stdout + result.stderr
        assert reason in result.stderr, label + ' did not reach ' + reason + ': ' + result.stderr

    expect_success(run_guest(generated_bytes), 'generated original binary')
    expect_failure(run_guest(generated_bytes, '--expect-input', 'ignored'),
                   'semantic-input-mismatch', 'wrong input expectation')
    expect_failure(run_guest(generated_bytes, '--expect-pixel', '0x001f'),
                   'semantic-pixel-mismatch', 'wrong pixel expectation')
    expect_failure(run_guest(generated_bytes, '--expect-sample', '1024'),
                   'semantic-sample-mismatch', 'wrong sample expectation')
    unknown_runner_option = run_guest(generated_bytes, '--unexpected')
    assert unknown_runner_option.returncode == 2 and 'usage:' in unknown_runner_option.stderr, \
        unknown_runner_option.stdout + unknown_runner_option.stderr

    def mutate_words(payload, changes):
        changed = bytearray(payload)
        for word_index, old, new in changes:
            offset = word_index * 2
            assert int.from_bytes(changed[offset:offset + 2], 'little') == old, 'mutation source word changed'
            changed[offset:offset + 2] = new.to_bytes(2, 'little')
        return bytes(changed)

    input_mutant = mutate_words(generated_bytes, [(106, 0xe204, 0xe208)])
    expect_failure(run_guest(input_mutant), 'semantic-input-mismatch', 'mutated A-button mask')
    expect_success(run_guest(input_mutant, '--expect-input', 'ignored',
                             '--expect-pixel', '0x07e0', '--expect-sample', '0'),
                   'matching ignored-input expectation')

    pixel_mutant = mutate_words(generated_bytes, [(236, 0xf800, 0x001f)])
    expect_failure(run_guest(pixel_mutant), 'semantic-pixel-mismatch', 'mutated guest tile color')
    expect_success(run_guest(pixel_mutant, '--expect-pixel', '0x001f'),
                   'matching changed full-frame pixel oracle')

    sample_mutant = mutate_words(generated_bytes, [(174, 0x0800, 0x0400), (176, 0xf800, 0xfc00)])
    expect_failure(run_guest(sample_mutant), 'semantic-sample-mismatch', 'mutated guest sound-RAM samples')
    expect_success(run_guest(sample_mutant, '--expect-sample', '1024'),
                   'matching changed PCM16 sample oracle')

    poll_removed = mutate_words(generated_bytes, [(104, 0x2562, 0x0009)])
    expect_success(run_guest(poll_removed, '--expect-input', 'unchanged',
                             '--expect-pixel', '0xf800', '--expect-sample', '2048'),
                   'poll-removal control: submitted input alone leaves guest output unchanged')

print('PASS: interactive_provenance; bounded exact admission, actual generated binary and causal semantic controls')
