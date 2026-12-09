"""Dormant-equivalence guard: every existing scene program keeps its recorded state.

The recorded state in tests/fixtures/sh4/dormant_equivalence.json was captured once
from the Core before Phase 12 changed it (--record). It is regression evidence, not an
independent oracle: it says "the observable result of these original programs did not
change", never "the result is correct". The recorded Core and header digests are
provenance metadata only; the pass condition is per-program equality of the observed
state with the recorded state, so later Core edits stay passable exactly when they
are dormant for these programs.

Groups: words (portable; programs come from the unedited encoders and test sources)
and compiled (local tier; the admitted compiled guest images must be present).
"""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import re
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')

ROOT = Path(__file__).resolve().parent.parent
RECORD_PATH = ROOT / 'tests/fixtures/sh4/dormant_equivalence.json'
CORE_PATH = 'src/dreamblast.c'
HEADER_PATH = 'include/dreamblast/dreamblast.h'
MAX_SOURCE_BYTES = 1024 * 1024
MAX_RECORD_BYTES = 1024 * 1024
MAX_MANIFEST_BYTES = 1024 * 1024
IMAGE_MAX = 65536
RUNNER_TIMEOUT = 120
LABEL = 'regression evidence captured from the pre-change Core; not an independent oracle'
SCENE_ADDRESS = 0x8C010000
BUTTON_A = 0x0004
PROGRAM_KEYS = ('id', 'group', 'tier', 'source', 'encoder', 'case', 'profile', 'load', 'entry',
                'budget', 'steps', 'input_schedule', 'audio_frames')
RECORD_KEYS = PROGRAM_KEYS + ('image_bytes', 'image_sha256', 'expected')
TOP_KEYS = ('schema', 'label', 'captured_with', 'programs')
CAPTURED_KEYS = ('core_source', 'core_source_sha256', 'header', 'header_sha256')
INPUT_KEYS = ('at', 'buttons', 'right_trigger', 'left_trigger', 'stick_x', 'stick_y')
# Scene-profile programs in tests/test_compiled_cpu.c; the diagnostic `added` array is excluded.
COMPILED_CPU_NAMES = ('literal', 'tst', 'bt', 'bt_not', 'bt_min', 'bt_max', 'bfs', 'bfs_not',
                      'bad_slot', 'literal_slot', 'fault_slot', 'push', 'push_same', 'bad_push',
                      'store', 'bad_store')
SCENE_PROFILE_ID = 'dreamcast-direct-load-scene'
# Exact program counts per group: 3 scene programs, 16 compiled-CPU programs and 1 diagnostic mailbox
# program are portable; 2 admitted compiled guests are local. A table or selection change that
# silently drops a program must change these numbers deliberately.
EXPECTED_PROGRAMS = {'words': 20, 'compiled': 2, 'all': 22}
EXPECTED_CONTROLS = 7


class Rejected(Exception):
    """A record, program or runner result was refused."""


def reject(condition, message):
    if not condition:
        raise Rejected(message)


def read_bounded(path, maximum):
    with Path(path).open('rb') as stream:
        payload = stream.read(maximum + 1)
    reject(len(payload) <= maximum, 'input exceeds the byte bound: ' + str(path))
    return payload


def strict_loads(text):
    def pairs(items):
        result = {}
        for key, value in items:
            reject(key not in result, 'duplicate JSON key: ' + key)
            result[key] = value
        return result

    def constant(token):
        raise Rejected('non-finite JSON constant: ' + token)

    return json.loads(text, object_pairs_hook=pairs, parse_constant=constant)


def sha256(payload):
    return hashlib.sha256(payload).hexdigest()


def event(at, buttons=0, right=0, left=0, x=128, y=128):
    return dict(zip(INPUT_KEYS, (at, buttons, right, left, x, y)))


def words_program(identifier, source, encoder, case, profile, budget, steps, schedule=(), audio=0,
                  load=SCENE_ADDRESS):
    return {'id': identifier, 'group': 'words', 'tier': 'portable', 'source': source,
            'encoder': encoder, 'case': case, 'profile': profile, 'load': load, 'entry': load,
            'budget': budget, 'steps': steps, 'input_schedule': list(schedule),
            'audio_frames': audio}


def portable_table():
    scene = 'tests/test_scene_framebuffer.c'
    table = [
        words_program('scene_framebuffer.two_page', scene, 'tools/encode_scene_fixture.py',
                      'case_two_page_guest_words', 'scene', 614440, 614440),
        words_program('scene_framebuffer.pvr_setup', scene, 'tools/encode_scene_fixture.py',
                      'case_pvr_setup_words', 'scene', 64, 64),
        words_program('interactive_devices.guest', 'tests/test_interactive_devices.c',
                      'tools/encode_interactive_fixture.py', 'case_interactive_guest_words', 'scene',
                      3000, 3000, [event(0), event(700, BUTTON_A, 0x12, 0xE7, 0x35, 0xC1)], 256),
    ]
    for name in COMPILED_CPU_NAMES:
        table.append(words_program('compiled_cpu.' + name, 'tests/test_compiled_cpu.c', None, name,
                                   'scene', 64, 64))
    table.append(words_program('diagnostic.mailbox', 'tests/fixtures/sh4/mailbox.words',
                               'tools/encode_fixture.py', None, 'diagnostic', 64, 64,
                               load=SCENE_ADDRESS))
    return table


def compiled_table(compiled, interactive):
    def entry(identifier, role, manifest, budget, schedule):
        image = manifest['image']
        return {'id': identifier, 'group': 'compiled', 'tier': 'local', 'source': 'manifest:' + role,
                'encoder': None, 'case': None, 'profile': 'scene', 'load': image['load'],
                'entry': image['entry'], 'budget': budget, 'steps': budget,
                'input_schedule': schedule, 'audio_frames': 0}

    return [
        entry('compiled_guest.static_172', 'compiled', compiled, 3000, [event(0, BUTTON_A)]),
        entry('compiled_guest.interactive_216', 'interactive', interactive, 6000,
              [event(0), event(2000, BUTTON_A, 0x12, 0xE7, 0x35, 0xC1)]),
    ]


def encode_words(program):
    source = program['source']
    if program['encoder'] is None:
        text = read_bounded(ROOT / source, MAX_SOURCE_BYTES).decode('utf-8')
        pattern = re.compile(r'const uint16_t ([A-Za-z0-9_]+)\[\]=\{([^}]*)\};')
        found = {name: body for name, body in pattern.findall(text)}
        reject(set(COMPILED_CPU_NAMES) <= set(found), 'compiled_cpu scene program is missing from source')
        tokens = [token.strip() for token in found[program['case']].split(',')]
        words = []
        for token in tokens:
            match = re.fullmatch(r'0x([0-9a-fA-F]{4})U', token)
            reject(match is not None, 'malformed word in compiled_cpu program ' + program['case'])
            words.append(int(match.group(1), 16))
        reject(words, 'empty compiled_cpu program ' + program['case'])
        return b''.join(word.to_bytes(2, 'little') for word in words)
    namespace = runpy.run_path(str(ROOT / program['encoder']))
    if program['case'] is None:
        return namespace['encode'](ROOT / source)
    text = namespace['read_bounded'](ROOT / source).decode('utf-8')
    return namespace['encode_source'](text, program['case'])


def load_manifest(path, role):
    path = Path(path)
    reject(path.is_file() and not path.is_symlink(), role + ' manifest is missing: skipped evidence is not evidence')
    manifest = strict_loads(read_bounded(path, MAX_MANIFEST_BYTES).decode('utf-8'))
    reject(manifest.get('profile') == SCENE_PROFILE_ID, role + ' manifest names a different profile')
    image = manifest.get('image')
    reject(isinstance(image, dict) and {'bytes', 'sha256', 'load', 'entry'} <= set(image),
           role + ' manifest image block is incomplete')
    binary = path.parent / 'guest.bin'
    reject(binary.is_file() and not binary.is_symlink(), role + ' admitted image is missing')
    payload = read_bounded(binary, IMAGE_MAX)
    reject(len(payload) == image['bytes'], role + ' image size differs from its manifest')
    reject(sha256(payload) == image['sha256'], role + ' image digest differs from its manifest')
    return manifest, payload


def build_images(selected, manifests):
    """Return [(program descriptor, image bytes or None)] for the whole table."""
    compiled = interactive = compiled_image = interactive_image = None
    if manifests['compiled'] is not None and manifests['interactive'] is not None:
        compiled, compiled_image = load_manifest(manifests['compiled'], 'compiled')
        interactive, interactive_image = load_manifest(manifests['interactive'], 'interactive')
    else:
        reject(selected == 'words', 'compiled group requires both admitted manifests')
        compiled = interactive = {'image': {'load': SCENE_ADDRESS, 'entry': SCENE_ADDRESS}}
    out = []
    for program in portable_table():
        image = encode_words(program) if selected in ('words', 'all') else None
        out.append((program, image))
    table = compiled_table(compiled, interactive)
    out.append((table[0], compiled_image if selected in ('compiled', 'all') else None))
    out.append((table[1], interactive_image if selected in ('compiled', 'all') else None))
    return out


def run_program(runner, program, image, work):
    binary = work / (program['id'].replace('.', '-') + '.bin')
    binary.write_bytes(image)
    arguments = [*runner, '--image', str(binary), '--profile', program['profile'],
                 '--load', str(program['load']), '--entry', str(program['entry']),
                 '--budget', str(program['budget']), '--steps', str(program['steps'])]
    for item in program['input_schedule']:
        arguments += ['--input', ':'.join(str(item[key]) for key in INPUT_KEYS)]
    if program['audio_frames']:
        arguments += ['--audio', str(program['audio_frames'])]
    try:
        result = subprocess.run(arguments, capture_output=True, text=True, timeout=RUNNER_TIMEOUT,
                                check=False)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise Rejected('runner could not complete for ' + program['id'] + ': ' + str(error))
    reject(result.returncode == 0, 'runner exited ' + str(result.returncode) + ' for ' + program['id']
           + ': ' + result.stderr.strip()[:200])
    reject(result.stderr == '', 'runner wrote to stderr for ' + program['id'])
    lines = result.stdout.splitlines()
    reject(len(lines) == 2 and lines[0].startswith('obs mode=bulk ') and
           lines[1].startswith('obs mode=step '), 'runner output shape changed for ' + program['id'])
    return lines


def descriptor(program, image):
    record = {key: program[key] for key in PROGRAM_KEYS}
    record['image_bytes'] = len(image)
    record['image_sha256'] = sha256(image)
    return record


def check_shape(record):
    reject(isinstance(record, dict) and tuple(sorted(record)) == tuple(sorted(TOP_KEYS)),
           'record keys differ from the schema')
    reject(record['schema'] == 1, 'unsupported record schema')
    reject(record['label'] == LABEL, 'record label changed')
    captured = record['captured_with']
    reject(isinstance(captured, dict) and sorted(captured) == sorted(CAPTURED_KEYS),
           'captured_with keys differ from the schema')
    reject(captured['core_source'] == CORE_PATH and captured['header'] == HEADER_PATH,
           'captured_with paths changed')
    for key in ('core_source_sha256', 'header_sha256'):
        reject(re.fullmatch(r'[0-9a-f]{64}', captured[key]) is not None, key + ' is not a sha256')
    reject(isinstance(record['programs'], list) and record['programs'], 'record has no programs')
    for item in record['programs']:
        reject(isinstance(item, dict) and sorted(item) == sorted(RECORD_KEYS),
               'program keys differ from the schema')
        reject(isinstance(item['expected'], list) and len(item['expected']) == 2 and
               all(isinstance(line, str) for line in item['expected']), 'expected block malformed')
        reject(isinstance(item['input_schedule'], list) and
               all(isinstance(e, dict) and sorted(e) == sorted(INPUT_KEYS) for e in item['input_schedule']),
               'input schedule malformed')


def verify(record, plan, selected, runner):
    check_shape(record)
    reject([item['id'] for item in record['programs']] == [program['id'] for program, _ in plan],
           'program inventory differs from the recorded inventory')
    reject(len(record['programs']) == EXPECTED_PROGRAMS['all'],
           'record holds %d programs, expected %d' % (len(record['programs']), EXPECTED_PROGRAMS['all']))
    selected_count = sum(1 for _, image in plan if image is not None)
    reject(selected_count == EXPECTED_PROGRAMS[selected],
           'selection exercises %d programs, expected %d' % (selected_count, EXPECTED_PROGRAMS[selected]))
    for item, (program, image) in zip(record['programs'], plan):
        if image is None:
            continue
        expected = descriptor(program, image)
        for key in expected:
            reject(item[key] == expected[key], 'recorded ' + key + ' differs for ' + program['id'])
    with tempfile.TemporaryDirectory(prefix='dormant-') as temp:
        work = Path(temp)
        checked = 0
        for item, (program, image) in zip(record['programs'], plan):
            if image is None:
                continue
            lines = run_program(runner, program, image, work)
            reject(lines == item['expected'], 'observed state differs from the record for ' + program['id']
                   + '\n  recorded: ' + item['expected'][0 if lines[0] != item['expected'][0] else 1]
                   + '\n  observed: ' + lines[0 if lines[0] != item['expected'][0] else 1])
            checked += 1
    reject(checked == EXPECTED_PROGRAMS[selected],
           'exercised %d programs, expected %d' % (checked, EXPECTED_PROGRAMS[selected]))
    return checked


def record_state(plan, runner):
    programs = []
    with tempfile.TemporaryDirectory(prefix='dormant-') as temp:
        for program, image in plan:
            reject(image is not None, 'record mode needs every program image')
            lines = run_program(runner, program, image, Path(temp))
            item = descriptor(program, image)
            item['expected'] = lines
            programs.append(item)
    return {
        'schema': 1,
        'label': LABEL,
        'captured_with': {
            'core_source': CORE_PATH,
            'core_source_sha256': sha256(read_bounded(ROOT / CORE_PATH, MAX_SOURCE_BYTES)),
            'header': HEADER_PATH,
            'header_sha256': sha256(read_bounded(ROOT / HEADER_PATH, MAX_SOURCE_BYTES)),
        },
        'programs': programs,
    }


def clone(record):
    return json.loads(json.dumps(record))


def expect_rejected(name, fragment, action):
    """The control must be rejected for its own reason, not for an unrelated schema, inventory or runner failure."""
    try:
        action()
    except Rejected as error:
        if fragment not in str(error):
            raise RuntimeError('Dormant equivalence rejected ' + name + ' for the wrong reason: ' + str(error)[:200])
        return 1
    raise RuntimeError('Dormant equivalence accepted incorrect ' + name)


def run_controls(record, plan, selected, runner):
    first = next(index for index, (_, image) in enumerate(plan) if image is not None)

    def mutate(change):
        changed = clone(record)
        change(changed)
        return changed

    def flip_digest(changed):
        line = changed['programs'][first]['expected'][0]
        at = line.index(' ram=') + 5
        changed['programs'][first]['expected'][0] = line[:at] + ('0' if line[at] != '0' else '1') + line[at + 1:]

    def change_budget(changed):
        changed['programs'][first]['budget'] += 1

    def add_key(changed):
        changed['unreviewed'] = 1

    skipped = [(program, None if index == first else image) for index, (program, image) in enumerate(plan)]
    executed = 0
    executed += expect_rejected('a changed digest', 'observed state differs',
                                lambda: verify(mutate(flip_digest), plan, selected, runner))
    executed += expect_rejected('a dropped program', 'program inventory differs',
                                lambda: verify(mutate(lambda c: c['programs'].pop()), plan, selected, runner))
    executed += expect_rejected('a changed budget', 'recorded budget differs',
                                lambda: verify(mutate(change_budget), plan, selected, runner))
    executed += expect_rejected('an unknown key', 'record keys differ',
                                lambda: verify(mutate(add_key), plan, selected, runner))
    executed += expect_rejected('a duplicate JSON key', 'duplicate JSON key',
                                lambda: strict_loads('{"schema":1,"schema":1}'))
    executed += expect_rejected('a nonzero runner exit', 'runner exited 3', lambda: verify(
        clone(record), plan, selected, [sys.executable, '-I', '-c', 'raise SystemExit(3)']))
    executed += expect_rejected('a silently skipped program', 'selection exercises',
                                lambda: verify(clone(record), skipped, selected, runner))
    return executed


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--group', choices=('words', 'compiled', 'all'), required=True)
    parser.add_argument('--runner', required=True)
    parser.add_argument('--compiled-manifest')
    parser.add_argument('--interactive-manifest')
    parser.add_argument('--record', action='store_true',
                        help='write the record from the CURRENT Core; use only against the unmodified Core')
    options = parser.parse_args(arguments)
    runner = [options.runner]
    manifests = {'compiled': options.compiled_manifest, 'interactive': options.interactive_manifest}
    plan = build_images(options.group, manifests)
    if options.record:
        reject(options.group == 'all', 'record mode needs --group all')
        record = record_state(plan, runner)
        RECORD_PATH.write_text(json.dumps(record, indent=2) + '\n', encoding='utf-8')
        print('RECORDED ' + str(len(record['programs'])) + ' programs')
        return 0
    record = strict_loads(read_bounded(RECORD_PATH, MAX_RECORD_BYTES).decode('utf-8'))
    checked = verify(record, plan, options.group, runner)
    controls = run_controls(record, plan, options.group, runner)
    reject(controls == EXPECTED_CONTROLS, 'ran %d controls, expected %d' % (controls, EXPECTED_CONTROLS))
    print('PASS: dormant_equivalence group=' + options.group + '; ' + str(checked)
          + ' programs match their recorded pre-change state; ' + str(controls)
          + ' mutation controls rejected for their expected reasons')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
