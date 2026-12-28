"""Probe-sweep controls: the private guard, the index projection, the error rungs and the tree scan.

A stub driver stands in for the build-gated probe binary, so this suite pins the runner without a
BIOS or the retail build. Every case prints one CONTROL line and the file ends with one PASS line.
The private-input and private-output roots are composed from fragments at runtime, so this tracked
file would still pass the tracked-tree scan if it were not excluded from it.

Standard library only, run as python3 -I; nothing is written inside the repository except the
git-ignored local/ staging the private-run cases create and remove.
"""
import ast
import contextlib
import io
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import disc_sweep  # noqa: E402
import probe_classify  # noqa: E402
import probe_rank  # noqa: E402

SWEEP = ROOT / 'tools' / 'disc_sweep.py'
RULE = ROOT / 'docs' / 'breadth-rule.json'
REGISTRY = probe_classify.load_registry(ROOT / 'docs' / 'probe-reasons.json')
CI_VARIABLES = ('CI', 'GITHUB_ACTIONS', 'GITLAB_CI', 'BUILDKITE', 'CIRCLECI', 'TRAVIS',
                'JENKINS_URL', 'APPVEYOR', 'TF_BUILD')
GIT_VARIABLES = ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE', 'GIT_OBJECT_DIRECTORY',
                 'GIT_ALTERNATE_OBJECT_DIRECTORIES')
ALLOWED_IMPORTS = {'argparse', 'json', 'math', 'os', 'pathlib', 'runpy', 'selectors', 'subprocess',
                   'sys', 'tempfile', 'time', 'disc_image', 'probe_classify', 'probe_rank'}

# Composed from fragments so this file never matches its own scan and the evidence contract's
# path pattern; the real scan also skips this file by name.
LOCAL_DOT = '.' + 'local/'
LOCAL_RETAIL = 'local/' + 'retail'
OWNER_HOME = '/' + 'Users' + '/'
SHARED_HOME = '/' + 'home' + '/'
DRIVE_PATH = 'C:' + chr(92)
PATH_LITERALS = (LOCAL_DOT, LOCAL_RETAIL, OWNER_HOME, SHARED_HOME, DRIVE_PATH)

FORBIDDEN_WORKFLOW = ('--bios', LOCAL_RETAIL, LOCAL_DOT)
PROBE_TOKEN = 'DREAMBLAST_ENABLE_RETAIL_PROBE'
PROBE_ALLOWED = (ROOT / '.github' / 'workflows' / 'check.yml',)

IDENTITY_KEYS = ('title', 'serial', 'disc_title', 'game_title', 'serial_number')
HASH_KEYS = ('disc_sha256', 'media_sha256', 'image_sha256')
# The same pinned allowlist as tests/test_private_guard.py. Append-only: a new match fails.
ALLOWLIST = {
    ('.gitignore', 'path'): frozenset({LOCAL_DOT}),
    ('scripts/hooks/pre-commit', 'path'): frozenset({LOCAL_DOT}),
    ('tools/disc_sweep.py', 'path'): frozenset({LOCAL_DOT, LOCAL_RETAIL}),
    ('tests/fixtures/sh4/holly_literals.json', 'identity'): frozenset({'title'}),
    ('tests/fixtures/sh4/outside_program_literals.json', 'identity'): frozenset({'title'}),
    ('tests/fixtures/sh4/paced_literals.json', 'identity'): frozenset({'title', 'image_sha256'}),
    ('tests/fixtures/sh4/dormant_equivalence.json', 'identity'): frozenset({'image_sha256'}),
    ('tests/fixtures/disc/rights.json', 'identity'): frozenset({'disc_sha256'}),
}
ALLOWLIST_PATHS = tuple(sorted({path for path, _ in ALLOWLIST}))
SCAN_EXCLUDED = {'tests/test_probe_sweep.py', 'tests/test_private_guard.py'}
READ_LIMIT = 8 * 1024 * 1024
BINARY_SNIFF = 8192
IDENTITY_PATTERN = re.compile(
    r'"(title|serial|disc_title|game_title|serial_number)"\s*:\s*"([^"]*)"')
HASH_PATTERN = re.compile(r'"(disc_sha256|media_sha256|image_sha256)"\s*:\s*"([0-9a-fA-F]+)"')

STUB_BODY = r'''
import json, os, signal, sys, time
mode = os.environ.get('PROBE_STUB_MODE', '')
if mode == 'sleep':
    time.sleep(30)
if mode == 'signal':
    os.kill(os.getpid(), signal.SIGKILL)
if mode == 'oversized':
    sys.stdout.write('x' * 70000)
    sys.stdout.flush()
    raise SystemExit(0)
if mode == 'unparseable':
    print('not json')
    raise SystemExit(0)
base = {'schema': 2, 'profile': 'dreamcast-bios-disc-boot', 'api_revision': 12,
        'build_identity': 'stub', 'registry_version': 1}
if mode == 'exit5':
    report = dict(base, status='harness-failure', stage='firmware-mapped',
                  detail={'stage': 'firmware-mapped', 'core_stop': 'run'})
    print(json.dumps(report, sort_keys=True))
    raise SystemExit(5)
if mode == 'refused':
    report = dict(base, status='refused', stage=None, reason='gdi_syntax',
                  detail={'sub_reason': 'gdi_syntax'})
    print(json.dumps(report, sort_keys=True))
    raise SystemExit(3)
if mode == 'schema1':
    report = {'schema': 1, 'status': 'refused', 'stage': 'arguments',
              'profile': 'dreamcast-hle-disc-boot', 'api_revision': 12,
              'build_identity': 'stub', 'reason': 'arguments'}
    print(json.dumps(report, sort_keys=True))
    raise SystemExit(3)
if mode == 'unknown-stage':
    report = dict(base, status='harness-failure', stage='bogus', detail={})
    print(json.dumps(report, sort_keys=True))
    raise SystemExit(4)
if mode == 'marker':
    report = dict(base, status='returned', stage='game-frame', marker='abcd', detail={})
    print(json.dumps(report, sort_keys=True))
    raise SystemExit(0)
report = dict(base, status='guest-stop', stage='firmware-mapped', stop=2,
              stop_name='fetch_fault', retired=0, pc=0xA0000000, fault_address=0xA0000000,
              opcode=0, detail={'fault_address': 0xA0000000, 'pc': 0xA0000000},
              stage_history=[{'stage': 'firmware-mapped', 'retired': 0}])
print(json.dumps(report, sort_keys=True))
raise SystemExit(4)
'''
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def clean_environment(**overrides):
    environment = {name: value for name, value in os.environ.items() if name not in CI_VARIABLES}
    for name in GIT_VARIABLES:
        environment.pop(name, None)
    environment.update(overrides)
    return environment


def driver_double(directory):
    path = Path(directory) / 'probe-stub.py'
    path.write_text('#!/usr/bin/env python3\n' + STUB_BODY, encoding='utf-8')
    path.chmod(0o755)
    return path


def run_sweep(*arguments, driver, env=None):
    command = [sys.executable, '-I', str(SWEEP), '--driver', str(driver), *arguments]
    return subprocess.run(command, capture_output=True, text=True, timeout=180, env=env)


def staging_directory(name):
    return ROOT / 'local' / 'retail' / ('probe-selftest-%d-%s' % (os.getpid(), name))


def remove_staging(path):
    shutil.rmtree(path, ignore_errors=True)
    for parent in (ROOT / 'local' / 'retail', ROOT / 'local'):
        try:
            parent.rmdir()
        except OSError:
            pass


def zero_case(temporary, stub):
    output = staging_directory('zero') / 'out'
    done = run_sweep('--probe', '--private-corpus', '--output', str(output),
                     '--bios', str(Path(temporary) / 'dummy.bin'), driver=stub,
                     env=clean_environment())
    assert done.returncode == 2, (done.returncode, done.stderr)
    assert done.stdout == '', done.stdout
    assert done.stderr == 'sweep: zero inputs\n', done.stderr
    remove_staging(output.parent)
    control('zero-inputs: a probe sweep with no images exits 2 with sweep: zero inputs')


def private_guard_cases(temporary, stub):
    """Each layered refusal is reachable on its own, in the fixed check order."""
    bios = str(Path(temporary) / 'dummy.bin')
    local = ROOT / 'local' / ('probe-selftest-%d' % os.getpid())
    retail = ROOT / 'local' / 'retail' / ('probe-selftest-%d' % os.getpid())
    cases = (
        ('requires-flag', ('--probe', '--bios', bios, '--output', str(local)),
         clean_environment(), 'private_mode_requires_flag'),
        ('not-ignored', ('--probe', '--private-corpus', '--bios', bios,
                         '--output', str(ROOT / 'docs' / 'probe-selftest')),
         clean_environment(), 'private_output_not_ignored'),
        ('outside-local', ('--probe', '--private-corpus', '--bios', bios,
                           '--output', str(ROOT / 'build' / 'probe-selftest')),
         clean_environment(), 'private_output_outside_local'),
        ('in-ci', ('--probe', '--private-corpus', '--bios', bios, '--output', str(retail)),
         clean_environment(GITHUB_ACTIONS='1'), 'private_mode_in_ci'),
        ('output-outside-retail', ('--probe', '--private-corpus', '--bios', bios,
                                   '--output', str(local)),
         clean_environment(), 'private_output_outside_retail'),
    )
    for name, arguments, environment, token in cases:
        done = run_sweep(*arguments, driver=stub, env=environment)
        assert done.returncode == 2, (name, done.returncode, done.stderr)
        assert done.stdout == '', (name, done.stdout)
        assert done.stderr == 'sweep: %s\n' % token, (name, done.stderr)
        control('private-guard-%s: refused %s' % (name, token))


def guard_message(function, repo, inputs):
    stream = io.StringIO()
    with contextlib.redirect_stderr(stream):
        code = function(repo, inputs)
    return code, stream.getvalue()


def input_guard_cases(temporary):
    repo = Path(temporary) / 'input-repo'
    repo.mkdir()
    done = subprocess.run(['git', '-C', str(repo), 'init', '-q'], capture_output=True,
                          env=clean_environment())
    assert done.returncode == 0, done.stderr
    for relative in ('local/retail', 'local/other'):
        (repo / relative).mkdir(parents=True)
    outside = repo / 'local' / 'other' / 'image.gdi'
    outside.write_bytes(b'')
    inside = repo / 'local' / 'retail' / 'image.gdi'
    inside.write_bytes(b'')
    code, message = guard_message(disc_sweep.probe_input_guard, repo, [outside])
    assert (code, message) == (2, 'sweep: private_input_outside_retail\n'), (code, message)
    control('probe-input-outside-retail: refused private_input_outside_retail')
    code, message = guard_message(disc_sweep.probe_input_guard, repo, [inside])
    assert (code, message) == (2, 'sweep: private_input_not_ignored\n'), (code, message)
    control('probe-input-not-ignored: refused private_input_not_ignored')
    (repo / '.gitignore').write_text('/local/\n', encoding='utf-8')
    code, message = guard_message(disc_sweep.probe_input_guard, repo, [inside])
    assert (code, message) == (None, ''), (code, message)
    control('probe-input-ignored: a git-ignored path under the retail root is accepted')


def projection_cases():
    observation = {'schema': 2, 'status': 'guest-stop', 'stage': 'firmware-mapped',
                   'profile': 'dreamcast-bios-disc-boot', 'stop': 2, 'stop_name': 'fetch_fault',
                   'pc': 0xA0000000, 'fault_address': 0xA0000000, 'opcode': 0,
                   'detail': {'fault_address': 0xA0000000, 'pc': 0xA0000000}}
    for index in (0, True, '1'):
        try:
            disc_sweep.project_probe_row(index, observation, REGISTRY)
        except ValueError as error:
            assert 'private_row_not_index' in str(error), (index, error)
        else:
            raise AssertionError(index)
    control('projection-non-index: a zero, boolean or text index is refused')
    try:
        disc_sweep.project_probe_row(1, dict(observation, stage='bogus'), REGISTRY)
    except ValueError as error:
        assert 'unknown stage' in str(error), error
    else:
        raise AssertionError('unknown stage accepted')
    control('projection-unknown-stage: a stage outside the registry is refused')
    original = probe_classify.classify
    probe_classify.classify = lambda value, registry: {
        'stage': 'firmware-mapped', 'code': 99, 'name': 'bogus', 'class': 'other', 'detail': {}}
    try:
        try:
            disc_sweep.project_probe_row(1, observation, REGISTRY)
        except ValueError as error:
            assert 'private_row_not_index' in str(error), error
        else:
            raise AssertionError('unknown code accepted')
    finally:
        probe_classify.classify = original
    control('projection-unknown-code: a code outside the registry is refused')
    refused = {'schema': 2, 'status': 'refused', 'stage': None, 'profile': 'dreamcast-bios-disc-boot',
               'reason': 'x', 'detail': {'sub_reason': '/tmp/secret'}}
    try:
        disc_sweep.project_probe_row(1, refused, REGISTRY)
    except ValueError as error:
        assert 'private_row_not_index' in str(error), error
    else:
        raise AssertionError('path-like detail accepted')
    control('projection-path-like: a path-like detail value is refused')
    row = disc_sweep.project_probe_row(1, observation, REGISTRY)
    assert row == {'index': 1, 'stage': 'firmware-mapped', 'code': 8, 'name': 'fetch_fault',
                   'class': 'guest-stop', 'detail': {'fault_address': 0xA0000000, 'pc': 0xA0000000}}, row
    control('projection-positive: a fetch_fault observation projects to code 8 at firmware-mapped')


def private_run_case(stub):
    staging = staging_directory('run')
    discs = staging / 'discs'
    discs.mkdir(parents=True)
    (discs / '01-a.gdi').write_bytes(b'one\n')
    (discs / '02-b.gdi').write_bytes(b'two\n')
    bios = staging / 'bios.bin'
    bios.write_bytes(b'firmware\n')
    output = staging / 'out'
    try:
        done = run_sweep('--probe', '--private-corpus', '--output', str(output),
                         '--bios', str(bios), '--corpus', str(discs), driver=stub,
                         env=clean_environment())
        assert done.returncode == 0, (done.returncode, done.stderr)
        assert done.stdout == 'sweep: probe total=2 errors=0\n', done.stdout
        assert sorted(path.name for path in output.iterdir()) == [
            'index.tsv', 'probe-0001.json', 'probe-0002.json', 'rank.json', 'summary.json'], sorted(
                path.name for path in output.iterdir())
        expected = disc_sweep.corpus_inputs([str(discs)])
        assert (output / 'index.tsv').read_text() == ''.join(
            '%d\t%s\n' % (index, path) for index, path in enumerate(expected, 1))
        first = json.loads((output / 'probe-0001.json').read_text())
        assert first == {'index': 1, 'stage': 'firmware-mapped', 'code': 8, 'name': 'fetch_fault',
                         'class': 'guest-stop',
                         'detail': {'fault_address': 0xA0000000, 'pc': 0xA0000000}}, first
        summary = json.loads((output / 'summary.json').read_text())
        assert summary == {'schema': 2, 'total': 2, 'errors': 0,
                           'stages': {'firmware-mapped': 2},
                           'codes': {'fetch_fault': 2}}, summary
        ranking = json.loads((output / 'rank.json').read_text())
        assert ranking == {'schema': 2, 'total': 2, 'errors': 0, 'refusals': 0,
                           'earliest_blocking_stage': 'firmware-mapped',
                           'ranked': [{'stage': 'firmware-mapped', 'count': 2,
                                       'reasons': [{'code': 8, 'name': 'fetch_fault', 'count': 2}]}]}, ranking
        for name in ('probe-0001.json', 'probe-0002.json'):
            row = json.loads((output / name).read_text())
            assert not ({'path', 'serial', 'marker', 'reads'} & set(row)), (name, row)
        control('private-run: two images wrote index.tsv, index-only rows and a counts-only summary')
    finally:
        remove_staging(staging)
    assert not staging.exists(), staging
    control('private-run-cleanup: the probe self-test staging directory was removed')


def error_cases(stub):
    staging = staging_directory('errors')
    discs = staging / 'discs'
    discs.mkdir(parents=True)
    (discs / 'one.gdi').write_bytes(b'image\n')
    bios = staging / 'bios.bin'
    bios.write_bytes(b'firmware\n')
    cases = (('sleep', 'timeout'), ('signal', 'signal:9'), ('oversized', 'oversized'),
             ('unparseable', 'unparseable'), ('exit5', 'exit:5'), ('schema1', 'schema'),
             ('unknown-stage', 'classification'))
    try:
        for mode, expected in cases:
            output = staging / ('out-' + mode)
            done = run_sweep('--probe', '--private-corpus', '--output', str(output),
                             '--bios', str(bios), '--corpus', str(discs), '--timeout', '0.2',
                             driver=stub, env=clean_environment(PROBE_STUB_MODE=mode))
            assert done.returncode == 0, (mode, done.returncode, done.stderr)
            assert done.stdout == 'sweep: probe total=1 errors=1\n', (mode, done.stdout)
            row = json.loads((output / 'probe-0001.json').read_text())
            assert row == {'index': 1, 'error': expected}, (mode, row)
            summary = json.loads((output / 'summary.json').read_text())
            assert summary == {'schema': 2, 'total': 1, 'errors': 1, 'stages': {}, 'codes': {}}, (
                mode, summary)
            control('error-%s: mapped to error/%s and kept out of the ladder' % (mode, expected))
    finally:
        remove_staging(staging)


def marker_case(stub):
    """A valid marker observation projects to code 21 without the marker value or an exception."""
    staging = staging_directory('marker')
    discs = staging / 'discs'
    discs.mkdir(parents=True)
    (discs / 'one.gdi').write_bytes(b'image\n')
    bios = staging / 'bios.bin'
    bios.write_bytes(b'firmware\n')
    output = staging / 'out'
    try:
        done = run_sweep('--probe', '--private-corpus', '--output', str(output),
                         '--bios', str(bios), '--corpus', str(discs), driver=stub,
                         env=clean_environment(PROBE_STUB_MODE='marker'))
        assert done.returncode == 0, (done.returncode, done.stderr)
        text = (output / 'probe-0001.json').read_text()
        row = json.loads(text)
        assert row == {'index': 1, 'stage': 'game-frame', 'code': 21, 'name': 'marker',
                       'class': 'success', 'detail': {}}, row
        assert 'abcd' not in text, text
        control('marker-projection: a marker observation keeps no marker value in the row')
    finally:
        remove_staging(staging)


def probe_arguments_case():
    """The private probe command declares the flash source with the flash, and omits both otherwise."""
    build = disc_sweep.probe_arguments('driver', 'bios', 'flash')
    command = build('disc.gdi')
    assert command == ['driver', '--bios', 'bios', '--flash', 'flash',
                       '--flash-source', 'owner', '--disc', 'disc.gdi'], command
    assert disc_sweep.probe_arguments('driver', 'bios', None)('disc.gdi') == [
        'driver', '--bios', 'bios', '--disc', 'disc.gdi']
    control('probe-arguments-flash-source: the owner flash arrives with its source and a generated one omits both')


def rank_cases():
    """The ranker's ordering, the error exclusion, the rule arms and the identity silence."""
    rule = json.loads(RULE.read_text(encoding='utf-8'))
    empty = probe_rank.rank([], REGISTRY, rule)
    assert empty == {'schema': 2, 'total': 0, 'errors': 0, 'refusals': 0,
                     'earliest_blocking_stage': None, 'ranked': []}, empty
    control('rank-empty: an empty row set ranks nothing with total 0 and no earliest stage')

    one = probe_rank.rank([{'index': 1, 'stage': 'PVR-init', 'code': 16, 'name': 'interrupt_wait',
                            'class': 'guest-stop', 'detail': {}}], REGISTRY, rule)
    operative = [arm for arm in rule['arms'] if arm['status'] == 'operative']
    assert one['earliest_blocking_stage'] == 'PVR-init' and one['ranked'][0]['count'] == 1, one
    assert len(operative) == 1 and operative[0]['id'] == 'one-title', operative
    assert operative[0]['minimum_titles'] == 1 and one['ranked'][0]['count'] >= 1, operative
    control('rank-single: one PVR-init row sets earliest_blocking_stage PVR-init with count 1')

    rows = [{'index': index, 'stage': 'PVR-init', 'code': 16, 'name': 'interrupt_wait',
             'class': 'guest-stop', 'detail': {}} for index in range(1, 4)]
    rows.append({'index': 4, 'stage': 'IP.BIN', 'code': 8, 'name': 'fetch_fault',
                 'class': 'guest-stop', 'detail': {}})
    ranked = probe_rank.rank(rows, REGISTRY, rule)
    assert ranked['earliest_blocking_stage'] == 'IP.BIN', ranked
    assert [entry['stage'] for entry in ranked['ranked']] == ['IP.BIN', 'PVR-init'], ranked
    assert ranked['ranked'][1]['count'] == 3, ranked
    control('rank-earliest-first: IP.BIN ranks before a higher-count PVR-init stop')

    reasons = probe_rank.rank([
        {'index': 1, 'stage': 'PVR-init', 'code': 17, 'name': 'infinite_loop',
         'class': 'guest-stop', 'detail': {}},
        {'index': 2, 'stage': 'PVR-init', 'code': 17, 'name': 'infinite_loop',
         'class': 'guest-stop', 'detail': {}},
        {'index': 3, 'stage': 'PVR-init', 'code': 16, 'name': 'interrupt_wait',
         'class': 'guest-stop', 'detail': {}}], REGISTRY, rule)['ranked'][0]['reasons']
    assert [(entry['code'], entry['count']) for entry in reasons] == [(17, 2), (16, 1)], reasons
    control('rank-reasons: two reasons at one stage order by count then numeric code')

    errors = probe_rank.rank([
        {'index': 1, 'stage': 'IP.BIN', 'code': 8, 'name': 'fetch_fault',
         'class': 'guest-stop', 'detail': {}},
        {'index': 2, 'error': 'timeout'}], REGISTRY, rule)
    assert errors['errors'] == 1 and errors['total'] == 2, errors
    assert sum(entry['count'] for entry in errors['ranked']) == 1, errors
    control('rank-errors: an error row raises errors and never enters the ranked list')

    refused = probe_rank.rank([
        {'index': 1, 'stage': None, 'code': 22, 'name': 'refused',
         'class': 'refusal', 'detail': {'sub_reason': 'gdi_syntax'}}], REGISTRY, rule)
    assert refused == {'schema': 2, 'total': 1, 'errors': 0, 'refusals': 1,
                       'earliest_blocking_stage': None, 'ranked': []}, refused
    control('rank-refusals: a pre-run refusal is counted apart and never ranked')

    malformed = probe_rank.rank([
        {'index': 1, 'stage': [], 'code': 8, 'name': 'fetch_fault',
         'class': 'guest-stop', 'detail': {}}], REGISTRY, rule)
    assert malformed['errors'] == 1 and malformed['total'] == 1 and malformed['ranked'] == [], malformed
    control('rank-malformed-stage: a row whose stage is not text is counted as an error, not raised')

    for stages in ([['not', 'a', 'string']], ['firmware-mapped', 7], 'firmware-mapped'):
        try:
            probe_rank.rank([], {'stages': stages}, rule)
        except ValueError as error:
            assert str(error) == 'registry_stages', error
        else:
            raise AssertionError('a registry with malformed stages was accepted')
    control('rank-malformed-registry: a registry whose stages are not all text is refused')

    try:
        probe_rank.rank([], {'stages': ['firmware-mapped'], 'entries': 'nope'}, rule)
    except ValueError as error:
        assert str(error) == 'registry_entries', error
    else:
        raise AssertionError('a registry without an entry list was accepted')

    named = probe_rank.rank([
        {'index': 1, 'stage': 'IP.BIN', 'code': 8,
         'name': '/' + 'Users/owner/secret/title', 'class': 'guest-stop', 'detail': {}}], REGISTRY, rule)
    assert named['ranked'][0]['reasons'] == [{'code': 8, 'name': 'fetch_fault', 'count': 1}], named
    control('rank-registry-name: the reason name comes from the registry, not the row')

    unknown = probe_rank.rank([
        {'index': 1, 'stage': 'IP.BIN', 'code': 99, 'name': 'bogus',
         'class': 'other', 'detail': {}}], REGISTRY, rule)
    assert unknown['errors'] == 1 and unknown['ranked'] == [], unknown
    control('rank-unknown-code: a code outside the registry is counted as an error row')

    probe_rank.validate_rule(rule)
    missing = {'schema': 1, 'arms': [arm for arm in rule['arms'] if arm['id'] != 'two-title']}
    try:
        probe_rank.validate_rule(missing)
    except ValueError as error:
        assert str(error) == 'rule_missing_arm', error
    else:
        raise AssertionError('a rule without the two-title arm was accepted')
    swapped = {'schema': 1, 'arms': [
        dict(arm, status='recorded' if arm['id'] == 'one-title' else 'operative')
        for arm in rule['arms']]}
    try:
        probe_rank.validate_rule(swapped)
    except ValueError as error:
        assert str(error) == 'rule_operative_arm', error
    else:
        raise AssertionError('a rule with the two-title arm operative was accepted')
    control('rank-rule-arms: both arms are required with the one-title arm operative')

    duplicated = {'schema': 1, 'arms': rule['arms'] + [dict(rule['arms'][0])]}
    try:
        probe_rank.validate_rule(duplicated)
    except ValueError as error:
        assert str(error) == 'rule_duplicate_arm', error
    else:
        raise AssertionError('a rule with a repeated arm id was accepted')
    control('rank-rule-duplicate: a repeated arm id is refused')

    text = json.dumps(probe_rank.rank([
        {'index': 1, 'stage': 'IP.BIN', 'code': 8, 'name': 'fetch_fault',
         'class': 'guest-stop', 'detail': {'path': '/secret'}}], REGISTRY, rule), sort_keys=True)
    for key in ('path', 'title', 'serial', 'marker', 'hash', 'detail', '/secret'):
        assert '"' + key + '"' not in text and key not in text, (key, text)
    control('rank-identity: the ranking carries no path, title, serial, marker or hash key')


def cli_cases(temporary):
    """The ranker CLI names one token on a missing input or bad rule and writes one JSON object on success."""
    scratch = Path(temporary) / 'rank-cli'
    scratch.mkdir()
    rows = scratch / 'rows'
    rows.mkdir()
    (rows / 'probe-0001.json').write_text(json.dumps(
        {'index': 1, 'stage': 'IP.BIN', 'code': 8, 'name': 'fetch_fault',
         'class': 'guest-stop', 'detail': {}}) + '\n', encoding='utf-8')
    rule = json.loads(RULE.read_text(encoding='utf-8'))
    registry_path = ROOT / 'docs' / 'probe-reasons.json'
    bad_schema = scratch / 'bad-schema.json'
    bad_schema.write_text(json.dumps(dict(rule, schema=2)), encoding='utf-8')
    missing_arm = scratch / 'missing-arm.json'
    missing_arm.write_text(json.dumps(
        {'schema': 1, 'arms': [arm for arm in rule['arms'] if arm['id'] != 'two-title']}), encoding='utf-8')
    bad_stages = scratch / 'bad-stages.json'
    bad_stages.write_text(json.dumps({'stages': [['not', 'text']], 'entries': []}), encoding='utf-8')
    missing = scratch / 'does-not-exist.json'

    def run(arguments):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = probe_rank.main(arguments)
        return code, out.getvalue(), err.getvalue()

    cases = (
        ('registry-missing', ['--rows', str(rows), '--registry', str(missing), '--rule', str(RULE)],
         'registry_missing'),
        ('rule-missing', ['--rows', str(rows), '--registry', str(registry_path), '--rule', str(missing)],
         'rule_missing'),
        ('rows-missing', ['--rows', str(scratch / 'no-rows'), '--registry', str(registry_path),
                          '--rule', str(RULE)], 'rows_missing'),
        ('rule-schema', ['--rows', str(rows), '--registry', str(registry_path), '--rule', str(bad_schema)],
         'rule_schema'),
        ('rule-missing-arm', ['--rows', str(rows), '--registry', str(registry_path), '--rule', str(missing_arm)],
         'rule_missing_arm'),
        ('registry-stages', ['--rows', str(rows), '--registry', str(bad_stages), '--rule', str(RULE)],
         'registry_stages'),
    )
    for name, arguments, token in cases:
        code, out, err = run(arguments)
        assert (code, out, err) == (2, '', 'probe_rank: %s\n' % token), (name, code, out, err)
        control('rank-cli-%s: exits 2 with the token %s' % (name, token))

    code, out, err = run(['--rows', str(rows), '--registry', str(registry_path), '--rule', str(RULE)])
    assert code == 0 and err == '' and out.count('\n') == 1, (code, out, err)
    result = json.loads(out)
    assert result['errors'] == 0 and result['earliest_blocking_stage'] == 'IP.BIN', result
    control('rank-cli-clean: a clean rows directory exits 0 with one JSON object')

    (rows / 'probe-0002.json').write_text(json.dumps(
        {'index': 2, 'stage': [], 'code': 8}) + '\n', encoding='utf-8')
    code, out, err = run(['--rows', str(rows), '--registry', str(registry_path), '--rule', str(RULE)])
    assert code == 0 and err == '', (code, out, err)
    assert json.loads(out)['errors'] == 1, out
    control('rank-cli-malformed-row: a malformed row exits 0 with one error counted')


def rank_emission_case(stub):
    """The probe private run writes rank.json beside summary.json, and the bytes are order-stable."""
    staging = staging_directory('rank')
    discs = staging / 'discs'
    discs.mkdir(parents=True)
    (discs / '01-a.gdi').write_bytes(b'one\n')
    (discs / '02-b.gdi').write_bytes(b'two\n')
    bios = staging / 'bios.bin'
    bios.write_bytes(b'firmware\n')
    output = staging / 'out'
    try:
        done = run_sweep('--probe', '--private-corpus', '--output', str(output),
                         '--bios', str(bios), '--corpus', str(discs), driver=stub,
                         env=clean_environment())
        assert done.returncode == 0, (done.returncode, done.stderr)
        assert (output / 'rank.json').is_file(), sorted(path.name for path in output.iterdir())
        rule = json.loads(RULE.read_text(encoding='utf-8'))
        rows = [
            {'index': 1, 'stage': 'IP.BIN', 'code': 8, 'name': 'fetch_fault',
             'class': 'guest-stop', 'detail': {}},
            {'index': 2, 'stage': 'PVR-init', 'code': 16, 'name': 'interrupt_wait',
             'class': 'guest-stop', 'detail': {}},
            {'index': 3, 'stage': 'PVR-init', 'code': 17, 'name': 'infinite_loop',
             'class': 'guest-stop', 'detail': {}}]
        forward = json.dumps(probe_rank.rank(rows, REGISTRY, rule), sort_keys=True,
                             separators=(',', ':'))
        backward = json.dumps(probe_rank.rank(list(reversed(rows)), REGISTRY, rule), sort_keys=True,
                              separators=(',', ':'))
        assert forward == backward, (forward, backward)
        control('private-run-rank: rank.json sits beside summary.json and the bytes are stable across row order')
    finally:
        remove_staging(staging)


def imported_names(path):
    tree = ast.parse(Path(path).read_text(encoding='utf-8'))
    names = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            names.update(alias.name.split('.')[0] for alias in node.names)
        elif isinstance(node, ast.ImportFrom) and node.module:
            names.add(node.module.split('.')[0])
    return names


def import_allowlist_case(temporary):
    assert sorted(imported_names(SWEEP) - ALLOWED_IMPORTS) == [], sorted(
        imported_names(SWEEP) - ALLOWED_IMPORTS)
    assert sorted(imported_names(ROOT / 'tools' / 'probe_classify.py') - {'json'}) == [], sorted(
        imported_names(ROOT / 'tools' / 'probe_classify.py') - {'json'})
    control('import-allowlist: the sweep imports only standard library, disc_image and probe_classify')
    planted = Path(temporary) / 'planted_sweep.py'
    planted.write_text(SWEEP.read_text(encoding='utf-8') + '\nimport socket\n', encoding='utf-8')
    assert sorted(imported_names(planted) - ALLOWED_IMPORTS) == ['socket'], sorted(
        imported_names(planted) - ALLOWED_IMPORTS)
    control('import-allowlist-mutation: a planted socket import is refused')


def workflow_errors(paths):
    errors = []
    for path in paths:
        text = Path(path).read_text(encoding='utf-8')
        for token in FORBIDDEN_WORKFLOW:
            if token in text:
                errors.append((Path(path).name, token))
    return errors


def probe_token_errors(paths):
    errors = []
    for path in paths:
        if PROBE_TOKEN in Path(path).read_text(encoding='utf-8') and Path(path) not in PROBE_ALLOWED:
            errors.append((Path(path).name, PROBE_TOKEN))
    return errors


def workflow_case(temporary):
    workflows = sorted((ROOT / '.github' / 'workflows').glob('*.yml'))
    assert workflows, 'no workflows to scan'
    assert workflow_errors(workflows) == [], workflow_errors(workflows)
    control('workflow-scan: no workflow names --bios, the retail path or the ignored directory')
    assert probe_token_errors(workflows) == [], probe_token_errors(workflows)
    control('workflow-probe: the retail-probe option is absent or confined to check.yml')
    planted = Path(temporary) / 'planted.yml'
    planted.write_text('jobs:\n  probe:\n    steps:\n      - run: driver --bios rom.bin\n',
                       encoding='utf-8')
    assert workflow_errors([planted]) == [('planted.yml', '--bios')], workflow_errors([planted])
    planted_probe = Path(temporary) / 'planted-probe.yml'
    planted_probe.write_text('jobs:\n  probe:\n    env:\n      ' + PROBE_TOKEN + ': ON\n',
                             encoding='utf-8')
    assert probe_token_errors([planted_probe]) == [('planted-probe.yml', PROBE_TOKEN)], (
        probe_token_errors([planted_probe]))
    control('workflow-mutation: a planted --bios and a planted probe option are refused')


def read_text(path):
    return Path(path).read_bytes()[:READ_LIMIT].decode('utf-8', 'replace')


def is_binary(path):
    with open(path, 'rb') as stream:
        return b'\0' in stream.read(BINARY_SNIFF)


def path_hits(text):
    return {literal for literal in PATH_LITERALS if literal in text}


def identity_hits(text):
    hits = set()
    for match in IDENTITY_PATTERN.finditer(text):
        if match.group(2).strip():
            hits.add(match.group(1))
    for match in HASH_PATTERN.finditer(text):
        hits.add(match.group(1))
    return hits


def allowlist_errors(relative, kind, literals):
    permitted = ALLOWLIST.get((relative, kind))
    if permitted is None:
        return ['%s: %s %s' % (relative, kind, ','.join(sorted(literals)))]
    extra = literals - permitted
    return ['%s: %s %s not permitted' % (relative, kind, ','.join(sorted(extra)))] if extra else []


def tracked_files():
    done = subprocess.run(['git', '-C', str(ROOT), 'ls-files', '-z'], capture_output=True,
                          timeout=60, env=clean_environment())
    assert done.returncode == 0, done.stderr
    return [name.decode('utf-8') for name in done.stdout.split(b'\0') if name]


def tree_errors(files, kind):
    errors = []
    for relative in files:
        if relative in SCAN_EXCLUDED:
            continue
        full = ROOT / relative
        if not full.is_file() or is_binary(full):
            continue
        text = read_text(full)
        if kind == 'path':
            literals = path_hits(text)
        elif relative.endswith('.json'):
            literals = identity_hits(text)
        else:
            continue
        if literals:
            errors.extend(allowlist_errors(relative, kind, literals))
    return errors


def scan_case(temporary):
    sentinel = Path(temporary) / 'sentinel.txt'
    sentinel.write_text('owner media at ' + LOCAL_RETAIL + '/index.tsv\n', encoding='utf-8')
    assert path_hits(read_text(sentinel)) == {LOCAL_RETAIL}, path_hits(read_text(sentinel))
    control('scan-path: a planted owner media path is flagged')
    title = Path(temporary) / 'title.json'
    title.write_text('{"title": "A Retail Title"}\n', encoding='utf-8')
    assert identity_hits(read_text(title)) == {'title'}, identity_hits(read_text(title))
    assert allowlist_errors(str(title), 'identity', identity_hits(read_text(title)))
    control('scan-title: a planted title in an unlisted JSON file is flagged')
    serial = Path(temporary) / 'serial.json'
    serial.write_text('{"serial_' + 'number": "T-' + '12345N"}\n', encoding='utf-8')
    assert identity_hits(read_text(serial)) == {'serial_number'}, identity_hits(read_text(serial))
    control('scan-serial: a planted serial key is flagged')
    digest = Path(temporary) / 'hash.json'
    digest.write_text('{"disc_sha256": "' + 'a' * 64 + '"}\n', encoding='utf-8')
    assert identity_hits(read_text(digest)) == {'disc_sha256'}, identity_hits(read_text(digest))
    control('scan-hash: a planted media hash key is flagged')
    rights = 'tests/fixtures/disc/rights.json'
    found = identity_hits(read_text(ROOT / rights))
    assert found == {'disc_sha256'}, found
    assert allowlist_errors(rights, 'identity', found) == [], allowlist_errors(rights, 'identity', found)
    control('scan-allowlisted: the provenance fixture matches its permitted literals')


def allowlist_case():
    expected = {
        ('.gitignore', 'path'), ('scripts/hooks/pre-commit', 'path'), ('tools/disc_sweep.py', 'path'),
        ('tests/fixtures/sh4/holly_literals.json', 'identity'),
        ('tests/fixtures/sh4/outside_program_literals.json', 'identity'),
        ('tests/fixtures/sh4/paced_literals.json', 'identity'),
        ('tests/fixtures/sh4/dormant_equivalence.json', 'identity'),
        ('tests/fixtures/disc/rights.json', 'identity'),
    }
    assert set(ALLOWLIST) == expected, sorted(set(ALLOWLIST) ^ expected)
    control('allowlist-names: exactly the three rule files and five provenance fixtures')
    assert all((ROOT / path).exists() for path in ALLOWLIST_PATHS), 'an allowlist path is missing'
    control('allowlist-exists: every allowlist path still exists')
    assert allowlist_errors('tests/fixtures/sh4/holly_literals.json', 'identity', {'title', 'serial'})
    control('allowlist-new-literal: a new literal in an allowlisted file still fails')


try:
    with tempfile.TemporaryDirectory(prefix='dreamblast-probe-sweep-') as temporary:
        stub = driver_double(temporary)
        zero_case(temporary, stub)
        private_guard_cases(temporary, stub)
        input_guard_cases(temporary)
        projection_cases()
        private_run_case(stub)
        error_cases(stub)
        marker_case(stub)
        rank_cases()
        cli_cases(temporary)
        probe_arguments_case()
        rank_emission_case(stub)
        import_allowlist_case(temporary)
        workflow_case(temporary)
        scan_case(temporary)
        files = tracked_files()
        assert tree_errors(files, 'path') == [], tree_errors(files, 'path')
        control('tracked-tree-path: no tracked file carries an owner media path')
        assert tree_errors(files, 'identity') == [], tree_errors(files, 'identity')
        control('tracked-tree-identity: tracked JSON identity keys match the pinned allowlist')
        allowlist_case()
except AssertionError:
    raise
assert controls == 62, controls
print('PASS: probe_sweep controls=%d' % controls)
