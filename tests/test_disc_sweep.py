"""Sweep suite: the exact generated-disc histogram, the classify controls, the error rungs and zero inputs.

The expected histogram is derived from the shared fault table, the generator's
fault list and the marker function, never copied. Every case prints one CONTROL
line and the file ends with one PASS line."""
import ast
import copy
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import time

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))
import disc_faults  # noqa: E402
import disc_image  # noqa: E402
import disc_sweep  # noqa: E402

DRIVER = Path(sys.argv[1]).resolve()
SWEEP = root / 'tools' / 'disc_sweep.py'
SEED = 12345
RUNG_ORDER = ('error', 'refused', 'guest-stop', 'budget', 'returned', 'marker')
CI_VARIABLES = ('CI', 'GITHUB_ACTIONS', 'GITLAB_CI', 'BUILDKITE', 'CIRCLECI', 'TRAVIS',
                'JENKINS_URL', 'APPVEYOR', 'TF_BUILD')
ALLOWED_IMPORTS = {'argparse', 'json', 'math', 'os', 'pathlib', 'runpy', 'selectors', 'signal',
                   'subprocess', 'sys', 'tempfile', 'time', 'disc_image', 'probe_classify',
                   'probe_rank'}
FORBIDDEN_WORKFLOW = ('--private-corpus', 'disc_sweep', 'local/')
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def clean_environment(**overrides):
    """The parent environment without the nine CI markers, so a private-mode child is not in CI."""
    environment = {name: value for name, value in os.environ.items() if name not in CI_VARIABLES}
    environment.update(overrides)
    return environment


def run_sweep(*arguments, driver=None, env=None):
    command = [sys.executable, '-I', str(SWEEP), '--driver', str(driver or DRIVER), *arguments]
    return subprocess.run(command, capture_output=True, text=True, timeout=180, env=env)


def expected_histogram(seed):
    """The ladder derived from the input set: one good disc and one input per named fault."""
    refused = 0
    groups = {}
    for reason in list(disc_faults.REASONS.values()) + list(disc_faults.EXTRA_INPUTS.values()):
        refused += 1
        groups[('refused', reason)] = groups.get(('refused', reason), 0) + 1
    marker = disc_image.marker_for(seed).hex()
    groups[('marker', marker)] = 1
    ordered = sorted(groups.items(), key=lambda item: (-item[1], RUNG_ORDER.index(item[0][0]), item[0][1]))
    rungs = {rung: 0 for rung in RUNG_ORDER}
    rungs['refused'] = refused
    rungs['marker'] = 1
    return {
        'schema': 1,
        'total': refused + 1,
        'ladder': {'refused': refused, 'booted': 0, 'marker': 1},
        'rungs': rungs,
        'groups': [{'rung': rung, 'key': key, 'count': count} for (rung, key), count in ordered],
    }


def diff_problems(actual_text, expected):
    """Every difference between a sweep's stdout and an expected histogram, named by field or group."""
    try:
        actual = json.loads(actual_text)
    except (TypeError, ValueError):
        return ['not json']
    if not isinstance(actual, dict):
        return ['not an object']
    found = []
    for key in ('schema', 'total', 'ladder', 'rungs'):
        if actual.get(key) != expected[key]:
            found.append(key)
    actual_groups = actual.get('groups')
    if not isinstance(actual_groups, list):
        found.append('groups')
    else:
        if len(actual_groups) != len(expected['groups']):
            found.append('group-count')
        actual_map = {(row.get('rung'), row.get('key')): row.get('count')
                      for row in actual_groups if isinstance(row, dict)}
        expected_map = {(row['rung'], row['key']): row['count'] for row in expected['groups']}
        for key in sorted(set(actual_map) | set(expected_map)):
            if actual_map.get(key) != expected_map.get(key):
                found.append('group:%s/%s' % key)
    return found


def build_inputs(directory):
    """The 11-input seed set: one good disc, one disc per fault, an empty .gdi and a non-GDI file."""
    inputs = Path(directory) / 'inputs'
    inputs.mkdir()
    disc_image.build(SEED, 'a').write(inputs / 'good')
    for name in disc_image.FAULTS:
        disc_image.build(SEED, disc_image.FAULTS[name], name).write(inputs / ('fault-' + name))
    (inputs / 'empty.gdi').write_bytes(b'')
    text = Path(directory) / 'notes.txt'
    text.write_text('not a gdi\n')
    return inputs, text


def histogram_case(temporary):
    inputs, text = build_inputs(temporary)
    done = run_sweep('--corpus', str(inputs), '--corpus', str(text), '--seed', str(SEED))
    assert done.returncode == 0, (done.returncode, done.stderr)
    expected = expected_histogram(SEED)
    wanted = json.dumps(expected, sort_keys=True, separators=(',', ':')) + '\n'
    assert diff_problems(done.stdout, expected) == [], diff_problems(done.stdout, expected)
    assert done.stdout == wanted, (done.stdout, wanted)
    mode = 'sweep: mode=corpus seed=%d expected_marker=%s' % (SEED, disc_image.marker_for(SEED).hex())
    assert mode in done.stderr, done.stderr
    control('exact-histogram: 11 generated inputs gave the derived ladder and group counts')
    mutated = copy.deepcopy(expected)
    for group in mutated['groups']:
        if group['rung'] == 'refused' and group['key'] == 'sector_read':
            group['count'] = 1
    assert mutated != expected
    problems = diff_problems(done.stdout, mutated)
    assert problems == ['group:refused/sector_read'], problems
    control('histogram-mutation: a changed sector_read count is reported as a mismatch')
    return expected


def report_line(**fields):
    base = {'schema': 1, 'status': 'returned', 'stage': 'run', 'profile': 'dreamcast-hle-disc-boot',
            'api_revision': 1, 'build_identity': 'control'}
    base.update(fields)
    return json.dumps(base, sort_keys=True, separators=(',', ':')) + '\n'


def classify_controls():
    marker = disc_image.marker_for(SEED)
    cases = (
        ('refused', 3, report_line(status='refused', stage='open', reason='gdi_syntax'), b'', ('refused', 'gdi_syntax')),
        ('marker', 0, report_line(serial_hex=marker.hex()), b'', ('marker', marker.hex())),
        ('returned', 0, report_line(serial_hex='00' * 16), b'', ('returned', 'returned')),
        ('budget', 4, report_line(status='guest-stop', stop=0, stop_name='budget', pc=0x8C010000, retired=1),
         b'', ('budget', 'budget')),
        ('guest-stop', 4, report_line(status='guest-stop', stop=7, stop_name='illegal_slot', pc=0x8C012345, retired=1),
         b'', ('guest-stop', 'illegal_slot@0x8c012')),
    )
    for name, code, line, stderr, wanted in cases:
        got = disc_sweep.classify(code, line.encode('utf-8'), stderr, marker)
        assert got == wanted, (name, got, wanted)
        control('classify-%s: exit %d mapped to %s/%s' % (name, code, got[0], got[1]))


def generate_case():
    done = run_sweep('--generate', '1', '--seed', str(SEED))
    assert done.returncode == 0, (done.returncode, done.stderr)
    report = json.loads(done.stdout)
    assert report['total'] == 1 and report['ladder']['marker'] == 1 and report['rungs']['marker'] == 1, report
    assert report['groups'] == [{'rung': 'marker', 'key': disc_image.marker_for(SEED).hex(), 'count': 1}], report
    assert 'sweep: mode=generate' in done.stderr, done.stderr
    control('generate-one: --generate 1 --seed 12345 reported marker=1')


def driver_double(directory, name, body):
    path = Path(directory) / name
    path.write_text('#!/usr/bin/env python3\n' + body)
    path.chmod(0o755)
    return path


def single_group(done):
    assert done.returncode == 0, (done.returncode, done.stderr)
    report = json.loads(done.stdout)
    assert report['total'] == 1, report
    return report['groups'][0]


def descendant_alive(pid):
    """Whether a process is still running, treating a zombie as dead.

    A killed orphan stays a zombie until its new parent reaps it, and `kill(pid, 0)`
    succeeds for a zombie. Read the process state from /proc where it exists so the
    container's unreaped child is not reported as a survivor."""
    stat = Path('/proc/%d/stat' % pid)
    try:
        text = stat.read_text()
        if text[text.rfind(')') + 2] == 'Z':
            return False
    except (OSError, IndexError):
        pass
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    return True


def timeout_case(temporary):
    child_file = Path(temporary) / 'child.pid'
    body = (
        'import subprocess, sys, time\n'
        'from pathlib import Path\n'
        'child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(30)"])\n'
        'Path(%r).write_text(str(child.pid))\n'
        'time.sleep(30)\n' % str(child_file)
    )
    double = driver_double(temporary, 'sleepy.py', body)
    done = run_sweep('--corpus', str(Path(temporary) / 'dummy.gdi'), '--timeout', '0.2', driver=double)
    group = single_group(done)
    assert group == {'rung': 'error', 'key': 'timeout', 'count': 1}, group
    deadline = time.monotonic() + 5
    while not child_file.exists() and time.monotonic() < deadline:
        time.sleep(0.01)
    assert child_file.exists(), 'the double did not record its child'
    pid = int(child_file.read_text())
    while time.monotonic() < deadline:
        if not descendant_alive(pid):
            break
        time.sleep(0.01)
    else:
        raise AssertionError('a descendant survived the process-group kill')
    control('error-timeout: a sleeping driver was killed as error/timeout and its child was reaped')


def signal_case(temporary):
    double = driver_double(temporary, 'signalled.py', 'import os, signal\nos.kill(os.getpid(), signal.SIGKILL)\n')
    done = run_sweep('--corpus', str(Path(temporary) / 'dummy.gdi'), driver=double)
    group = single_group(done)
    assert group['rung'] == 'error' and group['key'] == 'signal:9', group
    control('error-signal: a driver killed by a signal is error/signal:9')


def oversized_case(temporary):
    double = driver_double(temporary, 'oversized.py', 'import sys\nsys.stdout.write("x" * 70000)\nsys.stdout.flush()\n')
    done = run_sweep('--corpus', str(Path(temporary) / 'dummy.gdi'), driver=double)
    group = single_group(done)
    assert group == {'rung': 'error', 'key': 'oversized', 'count': 1}, group
    control('error-oversized: more than 64 KiB on stdout is error/oversized')


def unparseable_case(temporary):
    double = driver_double(temporary, 'unparseable.py', 'print("not json")\n')
    done = run_sweep('--corpus', str(Path(temporary) / 'dummy.gdi'), driver=double)
    group = single_group(done)
    assert group == {'rung': 'error', 'key': 'unparseable', 'count': 1}, group
    control('error-unparseable: a non-JSON line is error/unparseable')


def exit_five_case(temporary):
    line = report_line(status='harness-failure')
    body = 'import sys\nsys.stdout.write(%r)\nraise SystemExit(5)\n' % line
    double = driver_double(temporary, 'harness-failure.py', body)
    done = run_sweep('--corpus', str(Path(temporary) / 'dummy.gdi'), driver=double)
    group = single_group(done)
    assert group == {'rung': 'error', 'key': 'exit:5', 'count': 1}, group
    control('error-exit-5: a harness-failure line with exit 5 is error/exit:5')


def zero_case(temporary):
    empty = Path(temporary) / 'empty'
    empty.mkdir()
    cases = (('no-source', ()), ('empty-corpus', ('--corpus', str(empty))), ('generate-zero', ('--generate', '0')))
    for name, arguments in cases:
        done = run_sweep(*arguments)
        assert done.returncode == 2, (name, done.returncode, done.stderr)
        assert done.stdout == '', (name, done.stdout)
        assert done.stderr == 'sweep: zero inputs\n', (name, done.stderr)
        control('zero-inputs-%s: exit 2 with sweep: zero inputs' % name)


def private_guard_cases():
    """Each layered private-mode refusal is reachable on its own, in the fixed check order."""
    output = root / 'local' / ('sweep-selftest-%d' % os.getpid())
    cases = (
        ('requires-flag', ('--output', str(output)),
         clean_environment(), 'private_mode_requires_flag'),
        ('not-ignored', ('--output', str(root / 'docs' / 'sweep-selftest'), '--private-corpus'),
         clean_environment(), 'private_output_not_ignored'),
        ('outside-local', ('--output', str(root / 'build' / 'sweep-selftest'), '--private-corpus'),
         clean_environment(), 'private_output_outside_local'),
        ('in-ci', ('--output', str(output), '--private-corpus'),
         clean_environment(GITHUB_ACTIONS='1'), 'private_mode_in_ci'),
        ('json', ('--output', str(output), '--private-corpus', '--json', str(root / 'docs' / 'sweep.json')),
         clean_environment(), '--json is not available in private mode'),
    )
    for name, arguments, environment, token in cases:
        done = run_sweep(*arguments, env=environment)
        assert done.returncode == 2, (name, done.returncode, done.stderr)
        assert done.stdout == '', (name, done.stdout)
        assert done.stderr == 'sweep: %s\n' % token, (name, done.stderr)
        control('private-guard-%s: refused %s' % (name, token))


def project_row_cases():
    """Every rung projects to an exact row, and every malformed row is refused."""
    project_row = runpy.run_path(str(SWEEP))['project_row']
    assert project_row(1, 'error', 'timeout') == {'index': 1, 'rung': 'error', 'reason': 'timeout'}
    control('project-row-error: an error row is index, rung and reason only')
    assert project_row(2, 'refused', 'gdi_syntax') == {'index': 2, 'rung': 'refused', 'reason': 'gdi_syntax'}
    control('project-row-refused: a refused row is index, rung and reason only')
    assert project_row(3, 'guest-stop', 'illegal_slot@0x8c012') == {
        'index': 3, 'rung': 'guest-stop', 'stop_name': 'illegal_slot'}
    control('project-row-guest-stop: a guest stop keeps the stop name before the page bucket')
    marker = disc_image.marker_for(SEED).hex()
    for rung, key in (('budget', 'budget'), ('returned', 'returned'), ('marker', marker)):
        row = project_row(4, rung, key)
        assert row == {'index': 4, 'rung': rung}, (rung, row)
    control('project-row-keyless: budget, returned and marker rows are index and rung only')
    bad = ((0, 'error', 'timeout'), (True, 'error', 'timeout'), (1, 'unknown', 'x'),
           (1, 'error', ''), (1, 'refused', ''), (1, 'guest-stop', ''),
           (1, 'guest-stop', 'nopage'))
    for index, rung, key in bad:
        try:
            project_row(index, rung, key)
        except ValueError as error:
            assert 'private_row_not_index' in str(error), (index, rung, key, error)
        else:
            raise AssertionError((index, rung, key))
    control('project-row-refusals: a bad index, rung or key is refused private_row_not_index')


def private_run_case(temporary):
    """A good and an empty disc write index rows and a counts-only summary under git-ignored local/."""
    inputs = Path(temporary) / 'private-inputs'
    good = inputs / '01-good'
    disc_image.build(SEED, 'a').write(good)
    (good / 'disc.gdi').rename(good / '01-good.gdi')
    inputs.mkdir(exist_ok=True)
    (inputs / '02-empty.gdi').write_bytes(b'')
    output = root / 'local' / ('sweep-selftest-%d' % os.getpid())
    try:
        done = run_sweep('--corpus', str(inputs), '--private-corpus', '--output', str(output),
                         '--seed', str(SEED), env=clean_environment())
        assert done.returncode == 0, (done.returncode, done.stderr)
        assert done.stdout.startswith('sweep: private total=2 '), done.stdout
        assert 'mode=corpus' not in done.stderr, done.stderr
        names = sorted(path.name for path in output.iterdir())
        assert names == ['disc-0001.json', 'disc-0002.json', 'summary.json'], names
        first = json.loads((output / 'disc-0001.json').read_text())
        second = json.loads((output / 'disc-0002.json').read_text())
        assert first == {'index': 1, 'rung': 'marker'}, first
        assert second == {'index': 2, 'rung': 'refused', 'reason': 'gdi_syntax'}, second
        summary = json.loads((output / 'summary.json').read_text())
        assert summary == {'schema': 1, 'total': 2,
                           'ladder': {'refused': 1, 'booted': 0, 'marker': 1},
                           'rungs': {'error': 0, 'refused': 1, 'guest-stop': 0, 'budget': 0,
                                     'returned': 0, 'marker': 1}}, summary
        assert 'groups' not in summary, summary
        marker = disc_image.marker_for(SEED).hex()
        for name in ('disc-0001.json', 'disc-0002.json'):
            text = (output / name).read_text()
            row = json.loads(text)
            assert not ({'path', 'serial', 'reads', 'marker'} & set(row)), (name, row)
            assert marker not in text, name
        assert marker not in (output / 'summary.json').read_text()
        control('private-run: a good and an empty disc wrote index rows and a counts-only summary')
    finally:
        shutil.rmtree(output, ignore_errors=True)
        try:
            (root / 'local').rmdir()
        except OSError:
            pass
    assert not output.exists(), output
    control('private-run-cleanup: the self-test output directory was removed')


def imported_names(path):
    tree = ast.parse(Path(path).read_text(encoding='utf-8'))
    names = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            names.update(alias.name.split('.')[0] for alias in node.names)
        elif isinstance(node, ast.ImportFrom) and node.module:
            names.add(node.module.split('.')[0])
    return names


def import_allowlist_errors(path, allowed=ALLOWED_IMPORTS):
    return sorted(imported_names(path) - allowed)


def import_allowlist_case(temporary):
    assert import_allowlist_errors(SWEEP) == [], import_allowlist_errors(SWEEP)
    control('ast-allowlist: the sweep imports only its allowed standard-library modules')
    planted = Path(temporary) / 'planted_sweep.py'
    planted.write_text(SWEEP.read_text(encoding='utf-8') + '\nimport socket\n', encoding='utf-8')
    assert import_allowlist_errors(planted) == ['socket'], import_allowlist_errors(planted)
    control('ast-allowlist-mutation: a planted socket import is refused')


def workflow_scan_errors(paths, forbidden=FORBIDDEN_WORKFLOW):
    errors = []
    for path in paths:
        text = Path(path).read_text(encoding='utf-8')
        for token in forbidden:
            if token in text:
                errors.append((str(path), token))
    return errors


def workflow_scan_case(temporary):
    workflows = sorted((root / '.github' / 'workflows').glob('*.yml'))
    assert workflows, 'no workflows to scan'
    assert workflow_scan_errors(workflows) == [], workflow_scan_errors(workflows)
    control('workflow-scan: no workflow names the private mode or a local path')
    planted = Path(temporary) / 'planted.yml'
    planted.write_text('jobs:\n  sweep:\n    steps:\n      - run: tool --private-corpus\n', encoding='utf-8')
    assert workflow_scan_errors([planted]) == [(str(planted), '--private-corpus')], workflow_scan_errors([planted])
    control('workflow-scan-mutation: a planted private-mode reference is refused')


try:
    with tempfile.TemporaryDirectory(prefix='dreamblast-sweep-') as temporary:
        expected = histogram_case(temporary)
        classify_controls()
        generate_case()
        (Path(temporary) / 'dummy.gdi').write_bytes(b'')
        timeout_case(temporary)
        signal_case(temporary)
        oversized_case(temporary)
        unparseable_case(temporary)
        exit_five_case(temporary)
        zero_case(temporary)
        private_guard_cases()
        project_row_cases()
        private_run_case(temporary)
        import_allowlist_case(temporary)
        workflow_scan_case(temporary)
except AssertionError:
    print('seed=%d' % SEED, file=sys.stderr)
    raise
assert controls == 32, controls
print('PASS: disc_sweep inputs=%d refused=%d booted=%d marker=%d controls=%d' % (
    expected['total'], expected['ladder']['refused'], expected['ladder']['booted'], expected['ladder']['marker'], controls))
