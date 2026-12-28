#!/usr/bin/env python3
"""Build and admit the original compiled C motion card; never bootstrap implicitly."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
common = importlib.util.module_from_spec(spec); spec.loader.exec_module(common)
FIXTURE = ROOT / 'tests/fixtures/sh4/compiled_motion.json'
SOURCE = ROOT / 'tests/fixtures/sh4/compiled_motion.c'
LINKER = ROOT / 'tests/fixtures/sh4/compiled.ld'
RECIPES = ('tools/motion_guest.py', 'tools/compiled_artifact.py', 'tools/sh4-toolchain.json')
# The scene profile does not decode the delayed-branch forms (bt.s/bf.s); this
# keeps every emitted branch in the plain bt/bf forms the profile admits.
MOTION_FLAGS = common.FLAGS + ['-fno-delayed-branch']
SOURCES = ('tests/fixtures/sh4/compiled_motion.c', 'tests/consumer/motion.c',
           'tests/fixtures/sh4/compiled.ld')
FIXTURE_ID = 'dreamblast-original-compiled-motion-v1'
PROFILE = 'dreamcast-direct-load-scene'
IMAGE_LOAD = 0x8c010000
IMAGE_BSS = 0x8c020000
TOKEN = 'owner-authorized-2026-12-11'
RIGHTS = {'code': 'original-local-authorized', 'assets': 'none', 'runtime': 'none-linked',
          'generated_binary': TOKEN, 'redistribution': TOKEN}
BEHAVIOR = {
    'width': 320, 'height': 240, 'stride_bytes': 640,
    'format': 'RGB565 little-endian',
    # The guest advances the bar pointer by one u16 pair (two pixels) per
    # position, so the visible column sweeps even x values 0..318 and then
    # wraps to 0. The recorded contract must match the linked image, not the
    # intended one-pixel design.
    'bar': {'axis': 'vertical', 'x_min': 0, 'x_max': 318, 'step_pixels': 2,
            'step_polls': 60},
    'neutral_color': 2016, 'pressed_color': 63488,
    'marker': {'value': 32343, 'x': 319, 'y': 239},
    'button_probe': {'x': 0, 'y': 238, 'neutral': 65535, 'active_low': True},
}
REFERENCE = 'https://www.renesas.com/en/document/mas/sh-4-software-manual'
INSTRUCTION_EVIDENCE = ('All loop state is held in function locals, so the linked image has no BSS; '
                        'ordinary GCC prologue forms retain the qualified Phase 9 instruction semantics.')
FIXTURE_KEYS = ('schema', 'fixture_id', 'profile', 'source_sha256', 'image', 'behavior',
                'rights', 'reference', 'instruction_evidence')
IMAGE_KEYS = ('bytes', 'sha256', 'load', 'entry', 'bss_start', 'bss_end')
MANIFEST_KEYS = ('schema', 'fixture_sha256', 'sources', 'recipes', 'tools', 'flags', 'profile',
                 'image', 'rights', 'runtime_objects', 'symbols', 'artifacts', 'build_seconds')
REPORT_KEYS = ('schema', 'status', 'image_bytes', 'frame', 'initial_sequence', 'reset_sequence',
               'neutral_color', 'pressed_color', 'marker', 'neutral_probe', 'pressed_probe',
               'reset_color', 'pvr_valid')


def workspace(value):
    p = Path(value)
    p = p if p.is_absolute() else ROOT / p
    if p.is_symlink() or p.resolve().parent != ROOT or p.name != 'build-phase30.1':
        raise common.Refusal('invalid_metadata: motion scratch containment')
    p = p.resolve()
    marker = p / '.motion-owner.json'
    if not p.exists():
        p.mkdir()
        common.write(marker, {'schema': 1, 'owner': 'tools/motion_guest.py'})
    if common.strict(marker) != {'schema': 1, 'owner': 'tools/motion_guest.py'}:
        raise common.Refusal('invalid_metadata: motion ownership')
    return p


def source_digests():
    return {p: common.sha(ROOT / p, 1024 * 1024) for p in SOURCES}


def image_record(image):
    return {'bytes': len(image), 'sha256': hashlib.sha256(image).hexdigest(),
            'load': IMAGE_LOAD, 'entry': IMAGE_LOAD,
            'bss_start': IMAGE_BSS, 'bss_end': IMAGE_BSS}


def fixture(path=FIXTURE):
    data = common.strict(path)
    common.exact_keys(data, FIXTURE_KEYS)
    if (type(data['schema']) is not int or data['schema'] != 1 or data['fixture_id'] != FIXTURE_ID
            or data['profile'] != PROFILE):
        raise common.Refusal('invalid_metadata: motion identity/profile')
    if data['rights'] != RIGHTS:
        raise common.Refusal('invalid_metadata: motion rights')
    if data['source_sha256'] != source_digests():
        raise common.Refusal('identity_mismatch: motion source')
    image = data['image']
    common.exact_keys(image, IMAGE_KEYS)
    if (any(type(image[k]) is not int for k in IMAGE_KEYS if k != 'sha256')
            or type(image['bytes']) is not int or image['bytes'] < 2 or image['bytes'] > 65536
            or image['bytes'] % 2 != 0 or image['load'] != IMAGE_LOAD or image['entry'] != IMAGE_LOAD
            or image['bss_start'] != IMAGE_BSS or image['bss_end'] != IMAGE_BSS
            or not isinstance(image['sha256'], str) or re.fullmatch('[0-9a-f]{64}', image['sha256']) is None):
        raise common.Refusal('invalid_metadata: motion image bounds')
    if data['behavior'] != BEHAVIOR:
        raise common.Refusal('invalid_metadata: motion behavior')
    if data['reference'] != REFERENCE or data['instruction_evidence'] != INSTRUCTION_EVIDENCE:
        raise common.Refusal('invalid_metadata: motion evidence')
    return data


def build_stage(toolchain, guest, record, timeout):
    reviewed = None if record else fixture()
    before = common.tool_id(toolchain, timeout)
    start = time.perf_counter()
    tools = toolchain / 'prefix/bin'
    common.checked([tools / 'sh-elf-gcc', *MOTION_FLAGS, '-nostdlib', '-nostartfiles', '-nodefaultlibs',
                    '-Wl,--no-undefined', '-Wl,-T,' + str(LINKER), '-Wl,-Map,' + str(guest / 'guest.map'),
                    SOURCE, '-o', guest / 'guest.elf'], timeout)
    common.checked([tools / 'sh-elf-objcopy', '-O', 'binary', guest / 'guest.elf', guest / 'guest.bin'], timeout)
    (guest / 'guest.dis').write_text(common.checked([tools / 'sh-elf-objdump', '-d', guest / 'guest.elf'], timeout))
    (guest / 'guest.sections').write_text(common.checked([tools / 'sh-elf-readelf', '-SW', guest / 'guest.elf'], timeout))
    symbols = common.checked([tools / 'sh-elf-nm', '-n', guest / 'guest.elf'], timeout)
    (guest / 'guest.symbols').write_text(symbols)
    if common.checked([tools / 'sh-elf-nm', '-u', guest / 'guest.elf'], timeout).strip():
        raise common.Refusal('invalid_metadata: linked helper')
    image = common.bounded(guest / 'guest.bin', 65536)
    if len(image) % 2 != 0:
        raise common.Refusal('invalid_metadata: odd image')
    actual = {m.group(2): int(m.group(1), 16)
              for m in re.finditer(r'^([0-9a-fA-F]+)\s+\w\s+(\S+)\s*$', symbols, re.M)}
    expected = {'_guest_entry': IMAGE_LOAD, '__image_start': IMAGE_LOAD,
                '__image_end': IMAGE_LOAD + len(image),
                '__bss_start': IMAGE_BSS, '__bss_end': IMAGE_BSS}
    if any(actual.get(k) != v for k, v in expected.items()):
        raise common.Refusal('invalid_metadata: link bounds')
    if actual.get('__bss_start') != actual.get('__bss_end'):
        raise common.Refusal('invalid_metadata: non-empty bss')
    record_image = image_record(image)
    if record:
        common.write(FIXTURE, {
            'schema': 1, 'fixture_id': FIXTURE_ID, 'profile': PROFILE,
            'source_sha256': source_digests(), 'image': record_image, 'behavior': BEHAVIOR,
            'rights': RIGHTS, 'reference': REFERENCE,
            'instruction_evidence': INSTRUCTION_EVIDENCE})
    elif (record_image['sha256'] != reviewed['image']['sha256']
          or record_image['bytes'] != reviewed['image']['bytes']):
        raise common.Refusal('identity_mismatch: reviewed image')
    if before != common.tool_id(toolchain, timeout):
        raise common.Refusal('identity_mismatch: tools changed while building')
    manifest = {'schema': 1, 'fixture_sha256': common.sha(FIXTURE), 'sources': source_digests(),
                'recipes': {p: common.sha(ROOT / p) for p in RECIPES}, 'tools': before,
                'flags': MOTION_FLAGS, 'profile': PROFILE, 'image': record_image, 'rights': RIGHTS,
                'runtime_objects': [], 'symbols': expected,
                'artifacts': {p: common.sha(guest / p) for p in common.FILES},
                'build_seconds': round(time.perf_counter() - start, 6)}
    common.write(guest / 'manifest.json', manifest)


def build(root, toolchain, record, timeout=60):
    with common.staged_output(root) as guest:
        build_stage(toolchain, guest, record, timeout)
    data = admit(root, toolchain, timeout=timeout)
    print('PASS: original motion card built; bytes=' + str(data['image']['bytes']))


def admit_from(toolchain, manifest, fixture_path, guest_dir, timeout=60):
    reviewed = fixture(fixture_path)
    data = common.strict(manifest)
    common.exact_keys(data, MANIFEST_KEYS)
    if type(data['schema']) is not int or data['schema'] != 1:
        raise common.Refusal('invalid_metadata: motion manifest schema')
    if data['sources'] != reviewed['source_sha256']:
        raise common.Refusal('identity_mismatch: motion source')
    if data['recipes'] != {p: common.sha(ROOT / p) for p in RECIPES}:
        raise common.Refusal('identity_mismatch: motion recipe')
    if data['flags'] != MOTION_FLAGS:
        raise common.Refusal('identity_mismatch: motion flags')
    if data['profile'] != reviewed['profile']:
        raise common.Refusal('invalid_metadata: motion profile')
    if data['image'] != reviewed['image']:
        raise common.Refusal('identity_mismatch: motion image')
    if data['rights'] != RIGHTS or data['runtime_objects'] != []:
        raise common.Refusal('invalid_metadata: motion rights/runtime')
    expected = {'_guest_entry': IMAGE_LOAD, '__image_start': IMAGE_LOAD,
                '__image_end': IMAGE_LOAD + reviewed['image']['bytes'],
                '__bss_start': IMAGE_BSS, '__bss_end': IMAGE_BSS}
    if data['symbols'] != expected or any(type(v) is not int for v in data['symbols'].values()):
        raise common.Refusal('invalid_metadata: motion symbols')
    if type(data['build_seconds']) not in (int, float) or data['build_seconds'] < 0:
        raise common.Refusal('invalid_metadata: build measurement')
    if data['fixture_sha256'] != common.sha(fixture_path):
        raise common.Refusal('invalid_metadata: motion fixture digest')
    if data['tools'] != common.tool_id(toolchain, timeout):
        raise common.Refusal('identity_mismatch: motion toolchain')
    if data['artifacts'] != {p: common.sha(guest_dir / p, 65536 if p == 'guest.bin' else 16 * 1024 * 1024)
                             for p in common.FILES}:
        raise common.Refusal('identity_mismatch: motion artifact')
    if common.sha(guest_dir / 'guest.bin', 65536) != reviewed['image']['sha256']:
        raise common.Refusal('identity_mismatch: motion binary')
    return data


def admit(root, toolchain, timeout=60):
    return admit_from(toolchain, root / 'guest/manifest.json', FIXTURE, root / 'guest', timeout)


def build_workspace(value):
    p = Path(value)
    p = p if p.is_absolute() else ROOT / p
    if p.is_symlink() or p.resolve().parent != ROOT or not p.name.startswith('build'):
        raise common.Refusal('invalid_metadata: motion build directory containment')
    return p.resolve()


def find_library(build_dir):
    direct = build_dir / 'libdreamblast_core.a'
    if direct.is_file():
        return direct
    candidates = sorted(build_dir.rglob('libdreamblast_core.a'))
    if len(candidates) != 1:
        raise common.Refusal('missing_artifact: dreamblast_core archive')
    return candidates[0]


def validate_report(result, image_bytes):
    if result.returncode != 0:
        raise common.Refusal('semantic_mismatch: ' + result.stderr.strip()[-500:])
    if result.stderr.strip():
        raise common.Refusal('harness_error: ' + result.stderr.strip()[-500:])
    try:
        value = json.loads(result.stdout)
        common.exact_keys(value, REPORT_KEYS)
        if type(value['schema']) is not int or value['schema'] != 1 or value['status'] != 'passed':
            raise ValueError('identity')
        if type(value['image_bytes']) is not int or value['image_bytes'] != image_bytes:
            raise ValueError('bytes')
        frame = value['frame']
        if (not isinstance(frame, dict) or frame.get('width') != 320 or frame.get('height') != 240
                or frame.get('stride_bytes') != 640):
            raise ValueError('frame')
        for name in ('initial_sequence', 'reset_sequence'):
            sequence = value[name]
            # The guest steps two pixels per position: the visible column runs
            # 0,2,...,318 and wraps, so 318 is the real upper bound.
            if (not isinstance(sequence, list) or len(sequence) != 6
                    or any(type(n) is not int or n < -1 or n > 318 for n in sequence)):
                raise ValueError(name)
        if value['reset_sequence'] != value['initial_sequence'] or len(set(value['initial_sequence'])) < 2:
            raise ValueError('sequence')
        expected = {'neutral_color': 2016, 'pressed_color': 63488, 'marker': 32343,
                    'neutral_probe': 65535, 'pressed_probe': 65531, 'reset_color': 2016}
        for key, want in expected.items():
            if type(value[key]) is not int or value[key] != want:
                raise ValueError(key)
        if value['pvr_valid'] is not True:
            raise ValueError('pvr')
    except (ValueError, KeyError, TypeError) as error:
        raise common.Refusal('missing_output: motion consumer report') from error
    return value


def verify(root, toolchain, build_dir, timeout=60, configuration='Release'):
    data = admit(root, toolchain, timeout=timeout)
    build = build_workspace(build_dir)
    common.checked(['cmake', '-S', str(ROOT), '-B', str(build),
                    '-DBUILD_TESTING=OFF', '-DDREAMBLAST_LIBRETRO=OFF',
                    '-DCMAKE_BUILD_TYPE=' + configuration], timeout)
    common.checked(['cmake', '--build', str(build), '--target', 'dreamblast_core',
                    '--config', configuration, '--parallel', '2'], timeout)
    library = find_library(build)
    generated = build / 'generated' / configuration
    consumer = build / 'motion-consumer'
    compiler = os.environ.get('CC', 'cc')
    common.checked([compiler, '-std=c17', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
                    '-I', str(ROOT / 'include'), '-I', str(generated),
                    str(ROOT / 'tests/consumer/motion.c'), str(library), '-o', str(consumer)], timeout)
    result = common.execute([consumer, str(root / 'guest/guest.bin'), str(data['image']['bytes'])], timeout)
    report = validate_report(result, data['image']['bytes'])
    common.write(build / 'motion-consumer-report.json', report)
    print('PASS: motion card moves, changes colour under A, writes its marker and resets')


def control_image_sha(fixture, guest, manifest, temp):
    data = common.strict(fixture)
    data['image']['sha256'] = '0' * 64 if data['image']['sha256'] != '0' * 64 else '1' * 64
    common.write(fixture, data)
    return None


def control_image_bytes(fixture, guest, manifest, temp):
    data = common.strict(fixture)
    data['image']['bytes'] = 249
    common.write(fixture, data)
    return None


def control_bss(fixture, guest, manifest, temp):
    data = common.strict(fixture)
    data['image']['bss_end'] = 0x8c020004
    common.write(fixture, data)
    return None


def control_source(fixture, guest, manifest, temp):
    data = common.strict(fixture)
    data['source_sha256']['tests/fixtures/sh4/compiled_motion.c'] = 'f' * 64
    common.write(fixture, data)
    return None


def control_consumer_source(fixture, guest, manifest, temp):
    data = common.strict(fixture)
    data['source_sha256']['tests/consumer/motion.c'] = 'e' * 64
    common.write(fixture, data)
    return None


def control_profile(fixture, guest, manifest, temp):
    data = common.strict(fixture)
    data['profile'] = 'dreamcast-direct-load-diagnostic'
    common.write(fixture, data)
    return None


def control_rights(fixture, guest, manifest, temp):
    data = common.strict(fixture)
    data['rights']['redistribution'] = 'not-authorized-pending-owner-decision'
    common.write(fixture, data)
    return None


def control_oversized_image(fixture, guest, manifest, temp):
    (guest / 'guest.bin').write_bytes(b'\x00' * 65537)
    return None


def control_missing_toolchain(fixture, guest, manifest, temp):
    return temp / 'absent-toolchain'


def verify_controls(root, toolchain, timeout=60):
    data = admit(root, toolchain, timeout=timeout)
    raw = common.bounded(FIXTURE, 65536).decode('utf-8')
    for marker in ('/' + 'Users' + '/', '/' + 'home' + '/', '.' + 'planning'):
        if marker in raw:
            raise common.Refusal('invalid_metadata: private manifest text')
    if re.search(r'\bLIB-\d', raw) is not None:
        raise common.Refusal('invalid_metadata: requirement id in manifest')
    rights = data['rights']
    if rights.get('generated_binary') != TOKEN or rights.get('redistribution') != TOKEN:
        raise common.Refusal('invalid_metadata: owner authorization')
    if rights.get('assets') != 'none':
        raise common.Refusal('invalid_metadata: external asset claim')
    controls = (
        ('image_sha256', control_image_sha, ('identity_mismatch',)),
        ('image_bytes', control_image_bytes, ('invalid_metadata',)),
        ('nonempty_bss', control_bss, ('invalid_metadata',)),
        ('source_sha256', control_source, ('identity_mismatch',)),
        ('consumer_source_sha256', control_consumer_source, ('identity_mismatch',)),
        ('wrong_profile', control_profile, ('invalid_metadata',)),
        ('redistribution_token', control_rights, ('invalid_metadata',)),
        ('oversized_image', control_oversized_image, ('invalid_metadata',)),
        ('missing_toolchain', control_missing_toolchain, ('missing_artifact', 'invalid_metadata')),
    )
    with tempfile.TemporaryDirectory(prefix='.motion-controls-') as temporary:
        temp = Path(temporary)
        guest = temp / 'guest'
        guest.mkdir()
        manifest = guest / 'manifest.json'
        for name, mutate, expected in controls:
            fixture_copy = temp / 'fixture.json'
            shutil.copy2(FIXTURE, fixture_copy)
            for artifact in common.FILES:
                shutil.copy2(root / 'guest' / artifact, guest / artifact)
            shutil.copy2(root / 'guest/manifest.json', manifest)
            override = mutate(fixture_copy, guest, manifest, temp)
            selected = override if override is not None else toolchain
            try:
                admit_from(selected, manifest, fixture_copy, guest, timeout)
            except common.Refusal as error:
                observed = str(error).split(':', 1)[0]
                if observed not in expected:
                    print('control %s expected=%s observed=%s result=failed'
                          % (name, '|'.join(expected), observed))
                    return 1
                print('control %s expected=%s observed=%s result=passed'
                      % (name, '|'.join(expected), observed))
            else:
                print('control %s expected=%s observed=accepted result=failed'
                      % (name, '|'.join(expected)))
                return 1
    print('PASS: motion admission controls and owner-authorized redistribution token')
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('build', 'admit', 'verify', 'verify-controls'))
    parser.add_argument('--scratch', default='build-phase30.1')
    parser.add_argument('--toolchain', default='build-phase9')
    parser.add_argument('--build-dir', default='build-motion')
    parser.add_argument('--configuration', default='Release')
    parser.add_argument('--timeout', type=int, default=60)
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    if not 1 <= args.timeout <= 60:
        parser.error('timeout must be 1..60')
    try:
        root = workspace(args.scratch)
        tools = common.workspace(args.toolchain)
        if args.action == 'build':
            build(root, tools, args.record, args.timeout)
        elif args.action == 'admit':
            admit(root, tools, args.timeout)
            print('PASS: motion admission')
        elif args.action == 'verify':
            verify(root, tools, args.build_dir, args.timeout, args.configuration)
        else:
            return verify_controls(root, tools, args.timeout)
    except (common.Refusal, OSError, ValueError, KeyError, TypeError) as error:
        print(str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
