"""Offline evidence and isolation controls for the Phase 18 Linux lane."""
import base64
import contextlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('dreamblast_linux_portable', ROOT / 'tools/linux_portable.py')
linux = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = linux
spec.loader.exec_module(linux)

REF = '0123456789abcdef0123456789abcdef01234567'
IMAGE_ID = 'sha256:' + 'a' * 64
BASE_ID = 'sha256:' + 'b' * 64
BASE_DIGEST = 'ubuntu@sha256:' + 'c' * 64
POLICY = json.loads((ROOT / 'tests/required-suites.json').read_text(encoding='utf-8'))
PORTABLE = POLICY['portable']


def junit_text(skip_first=False, names=None, skipped_child=False):
    """The shape ctest writes: one testsuite root, each case carrying a time and a run status."""
    names = list(PORTABLE if names is None else names)
    cases = []
    for index, name in enumerate(names):
        if skip_first and index == 0:
            cases.append('<testcase name="%s" time="0.1" status="notrun"><skipped/></testcase>' % name)
        elif skipped_child and index == 0:
            cases.append('<testcase name="%s" time="0.1" status="run"><skipped/></testcase>' % name)
        else:
            cases.append('<testcase name="%s" time="0.1" status="run"/>' % name)
    skipped = 1 if skip_first else 0
    return ('<testsuite name="Linux-cc" tests="%d" failures="0" errors="0" disabled="0" skipped="%d">%s'
            '</testsuite>') % (len(names), skipped, ''.join(cases))


def valid_fixture(tmp):
    check = {
        'outcome': 'passed', 'tier': 'portable', 'executed': list(PORTABLE),
        'configuration': 'Release', 'build_identity': 'identity',
    }
    junit = junit_text()
    check_path = tmp / 'portable.check.json'
    junit_path = tmp / 'portable.junit.xml'
    check_path.write_text(json.dumps(check), encoding='utf-8')
    junit_path.write_text(junit, encoding='utf-8')
    record = {
        'schema': 1, 'status': 'executed', 'ref': REF,
        'platform': 'linux/amd64', 'uname_machine': 'x86_64', 'host_machine': 'arm64',
        'image': {'id': IMAGE_ID, 'base_ref': 'ubuntu:24.04', 'base_id': BASE_ID, 'base_digest': BASE_DIGEST},
        'tools': {'gcc': 'gcc (Ubuntu 13.3.0) 13.3.0', 'cmake': 'cmake version 3.28.3', 'python': 'Python 3.12.3'},
        'elapsed_seconds': 18.5, 'bundle_bytes': 1024, 'bundle_sha256': 'd' * 64,
        'exit_status': 0, 'check_file': check_path.name, 'junit_file': junit_path.name,
        'check_sha256': linux.sha256_file(check_path), 'junit_sha256': linux.sha256_file(junit_path),
    }
    return record


PRINTED = []


def report(label, text):
    """The one place a control line is printed; the final count is read from here."""
    PRINTED.append(label)
    print('CONTROL %s %s' % (label, text))


def refused(label, fragment, callback, *args):
    try:
        callback(*args)
    except (ValueError, AssertionError) as error:
        assert fragment in str(error), (label, fragment, str(error))
        report(label, 'refused: ' + str(error)[:100])
        return
    raise AssertionError('control accepted: ' + label)


@contextlib.contextmanager
def patched(**values):
    old = {name: getattr(linux, name) for name in values}
    for name, value in values.items():
        setattr(linux, name, value)
    try:
        yield
    finally:
        for name, value in old.items():
            setattr(linux, name, value)


PREFLIGHT_RECORD = {
    'phase_entry_ref': REF, 'core_lines': 1, 'core_line_limit': 3150, 'core_source_count': 1,
    'core_inputs': [], 'core_inputs_sha256': 'e' * 64,
    'retained_toolchain': {'gcc_archive': {'name': 'gcc.tar.xz', 'bytes': 1, 'sha512': 'f' * 128}, 'toolchain_tools': {}},
    'reviewed_inputs': {'files': [], 'vector_entries': 167, 'retained_vector_files': 167},
    'durations_seconds': {},
}
BASE_INSPECT = json.dumps([{'Id': BASE_ID, 'RepoDigests': [BASE_DIGEST], 'Os': 'linux', 'Architecture': 'amd64'}])
TAG_INSPECT = json.dumps([{'Id': IMAGE_ID, 'Os': 'linux', 'Architecture': 'amd64'}])


class FakeDocker:
    """Stands in for bounded_process: records every argv and answers by the docker verb."""

    def __init__(self, fail=None, missing_recorded=False, wrong_identity=False, raises=None,
                 digest_differs=False, tag_differs=False):
        self.calls = []
        self.envelope = b''
        self.run_timeout = None
        self.digest_differs = digest_differs
        self.tag_differs = tag_differs
        self.fail = fail
        self.missing_recorded = missing_recorded
        self.wrong_identity = wrong_identity
        self.raises = raises

    def verbs(self):
        return [' '.join(call[:3]) for call in self.calls]

    def __call__(self, argv, timeout, stdin=None, limit=0, env=None):
        argv = [str(part) for part in argv]
        self.calls.append(argv)
        if self.raises is not None:
            raise self.raises
        verb = argv[1] if len(argv) > 1 else ''
        if verb == self.fail:
            return 1, ('Error: ' + verb + ' failed').encode(), 0.0
        if verb == 'info':
            return 0, b'29.0.0', 0.0
        if verb == 'pull':
            return 0, b'pulled', 0.0
        if verb == 'build':
            return 0, b'built', 0.0
        if verb == 'run':
            self.run_timeout = timeout
            return 1, self.envelope, 0.0
        if verb == 'image' and argv[2] == 'inspect':
            if argv[3] == BASE_DIGEST and self.digest_differs:
                return 0, json.dumps([{'Id': BASE_ID, 'RepoDigests': ['ubuntu@sha256:' + '8' * 64],
                                       'Os': 'linux', 'Architecture': 'amd64'}]).encode(), 0.0
            if argv[3] == linux.BASE_REF and self.tag_differs:
                return 0, json.dumps([{'Id': 'sha256:' + '7' * 64, 'RepoDigests': [BASE_DIGEST],
                                       'Os': 'linux', 'Architecture': 'amd64'}]).encode(), 0.0
            if argv[3] in (linux.BASE_REF, BASE_DIGEST):
                return 0, BASE_INSPECT.encode(), 0.0
            if argv[3] == IMAGE_ID and self.missing_recorded:
                return 1, b'Error response from daemon: No such image: ' + IMAGE_ID.encode(), 0.0
            if argv[3] == IMAGE_ID and self.wrong_identity:
                return 0, json.dumps([{'Id': 'sha256:' + '9' * 64, 'Os': 'linux', 'Architecture': 'amd64'}]).encode(), 0.0
            return 0, TAG_INSPECT.encode(), 0.0
        return 1, b'unexpected command', 0.0


def recorded_identity():
    return {'schema': 1, 'image_id': IMAGE_ID, 'image_tag': 'dreamblast-phase18-portable:test',
            'base_ref': linux.BASE_REF, 'base_digest': BASE_DIGEST, 'base_id': BASE_ID,
            'platform': 'linux/amd64', 'dockerfile_sha256': linux.sha256_file(linux.DOCKERFILE),
            'resolved_utc': '2026-01-01T00:00:00+00:00'}


class Sandbox:
    """A throwaway repository root holding only the ignored build directory the route writes into."""

    def __init__(self, tmp):
        self.root = Path(tmp) / 'sandbox-root'
        (self.root / 'build-p18').mkdir(parents=True)
        self.count = 0

    def scratch(self, with_image=False):
        self.count += 1
        name = 'build-p18/task%d' % self.count
        directory = self.root / name
        directory.mkdir(parents=True)
        if with_image:
            linux.write_json(directory / 'image.json', recorded_identity())
        return name, directory

    def run(self, fake, with_image=False, rebuild=True):
        # The route default is no rebuild; every control here that needs a pull or build opts in explicitly.
        name, directory = self.scratch(with_image)
        with patched(ROOT=self.root, bounded_process=fake, preflight=lambda ref, toolchain: PREFLIGHT_RECORD):
            record, status = linux.run(REF, name, name + '/final.json', rebuild=rebuild)
        return record, status, directory


def tracked_state():
    return subprocess.run(['git', 'status', '--porcelain'], cwd=ROOT, capture_output=True, text=True,
                          timeout=20, check=True).stdout


def phase_directories():
    phases = ROOT / ('.plan' + 'ning') / 'phases'
    return sorted(path.name for path in phases.iterdir()) if phases.is_dir() else []


def route_controls(tmp):
    sandbox = Sandbox(tmp)
    legacy = ROOT / ('.plan' + 'ning') / 'phases' / ('18-real-c-debt' + '-and-closeout')

    # Preflight note: a simulated unavailable run writes inside its scratch and touches nothing tracked.
    before_state, before_phases = tracked_state(), phase_directories()
    record, status, directory = sandbox.run(FakeDocker(raises=OSError('daemon down')))
    assert record['status'] == 'unavailable' and (directory / 'preflight.md').is_file()
    assert tracked_state() == before_state and phase_directories() == before_phases and not legacy.exists()
    assert not any(path.name.startswith('18-') for path in (sandbox.root).rglob('*') if path.is_dir())
    report('unavailable-run-keeps-note-in-scratch-and-tracked-tree-clean', 'passed')

    # Reason codes ride on the refusal.
    record, status, _ = sandbox.run(FakeDocker(raises=TimeoutError('process time limit exceeded')))
    assert record['reason_code'] == 'docker_daemon_unavailable', record
    report('docker-info-timeout-records-daemon-unavailable', 'passed')

    record, status, _ = sandbox.run(FakeDocker(raises=FileNotFoundError('docker')))
    assert record['reason_code'] == 'docker_daemon_unavailable', record
    report('missing-docker-binary-records-daemon-unavailable', 'passed')

    record, status, _ = sandbox.run(FakeDocker(fail='pull'))
    assert record['reason_code'] == 'base_image_unavailable', record
    report('pull-failure-records-base-image-unavailable', 'passed')

    record, status, _ = sandbox.run(FakeDocker(fail='build'))
    assert record['reason_code'] == 'image_build_failed', record
    report('build-failure-records-image-build-failed', 'passed')

    try:
        with patched(bounded_process=FakeDocker(raises=subprocess.TimeoutExpired(['docker'], 1))):
            linux.command_text(['docker', 'wait'], reason_code='image_build_failed')
    except linux.Refusal as error:
        assert error.reason_code == 'image_build_failed'
    else:
        raise AssertionError('TimeoutExpired escaped command_text')
    report('final-wait-timeout-is-a-coded-refusal', 'passed')

    # A recorded image that is gone.
    fake = FakeDocker(missing_recorded=True)
    record, status, _ = sandbox.run(fake, with_image=True, rebuild=False)
    assert record['status'] == 'unavailable' and record['reason_code'] == 'image_build_failed', record
    assert 'gone' in record['reason'] and 'network' in record['reason'], record
    assert not any(call[1] in ('pull', 'build') for call in fake.calls), fake.verbs()
    report('recorded-image-gone-without-rebuild-issues-no-pull-or-build', 'passed')

    fake = FakeDocker(missing_recorded=True, fail='pull')
    record, status, _ = sandbox.run(fake, with_image=True, rebuild=True)
    assert any(call[1] == 'pull' for call in fake.calls), fake.verbs()
    assert record['reason_code'] == 'base_image_unavailable', record
    report('recorded-image-gone-with-rebuild-reaches-pull', 'passed')

    # The route default never pulls or builds; a rebuild is an explicit opt-in that keeps the approved base digest.
    import inspect
    assert inspect.signature(linux.run).parameters['rebuild'].default is False
    assert inspect.signature(linux._run).parameters['rebuild'].default is False
    assert inspect.signature(linux._prepare_image).parameters['rebuild'].default is False
    for with_image in (True, False):
        fake = FakeDocker(missing_recorded=True)
        name, directory = sandbox.scratch(with_image)
        with patched(ROOT=sandbox.root, bounded_process=fake, preflight=lambda ref, toolchain: PREFLIGHT_RECORD):
            record, status = linux.run(REF, name, name + '/final.json')
        assert record['status'] == 'unavailable' and record['reason_code'] == 'image_build_failed' and status == 1, record
        assert 'needs the network' in record['reason'] and '--rebuild' in record['reason'], record
        assert not any(call[1] in ('pull', 'build') for call in fake.calls), fake.verbs()
    report('default-run-never-pulls-or-builds', 'passed')

    captured = []
    with patched(run=lambda ref, scratch, record, rebuild=None: (captured.append(rebuild), ({'status': 'unavailable'}, 1))[1]):
        linux.main(['run', '--ref', REF, '--scratch', 'x', '--record', 'x/y.json'])
        linux.main(['run', '--ref', REF, '--scratch', 'x', '--record', 'x/y.json', '--rebuild'])
        linux.main(['run', '--ref', REF, '--scratch', 'x', '--record', 'x/y.json', '--rebuild', '--no-rebuild'])
    assert captured == [False, True, False], captured
    report('rebuild-is-an-explicit-opt-in-flag', 'passed')

    fake = FakeDocker(missing_recorded=True)
    name, directory = sandbox.scratch(with_image=True)
    with patched(ROOT=sandbox.root, bounded_process=fake, preflight=lambda ref, toolchain: PREFLIGHT_RECORD):
        record, status = linux.run(REF, name, name + '/final.json', rebuild=True)
    pulls = [call for call in fake.calls if call[1] == 'pull']
    assert [call[-1] for call in pulls] == [BASE_DIGEST], pulls
    kept = json.loads((directory / 'image.json').read_text(encoding='utf-8'))
    assert kept['base_digest'] == BASE_DIGEST and kept['base_id'] == BASE_ID and kept['base_ref'] == linux.BASE_REF, kept
    report('rebuild-pulls-the-recorded-digest-and-keeps-the-approved-base', 'passed')

    for label, options, fragment in (
            ('rebuild-refuses-pulled-content-with-another-digest', {'digest_differs': True}, 'differs from the recorded approved digest'),
            ('rebuild-refuses-a-local-tag-that-is-other-content', {'tag_differs': True}, 'not the recorded approved base content')):
        fake = FakeDocker(missing_recorded=True, **options)
        name, directory = sandbox.scratch(with_image=True)
        before = (directory / 'image.json').read_bytes()
        with patched(ROOT=sandbox.root, bounded_process=fake, preflight=lambda ref, toolchain: PREFLIGHT_RECORD):
            record, status = linux.run(REF, name, name + '/final.json', rebuild=True)
        assert record['status'] == 'unavailable' and record['reason_code'] == 'base_image_unavailable', record
        assert fragment in record['reason'], record
        assert not any(call[1] == 'build' for call in fake.calls), fake.verbs()
        assert (directory / 'image.json').read_bytes() == before
        report(label, 'passed')

    _, directory = sandbox.scratch(with_image=True)
    refused('recorded-image-wrong-identity-still-refuses-hard', 'identity no longer matches',
            lambda: patched_prepare(FakeDocker(wrong_identity=True), directory))

    _, directory = sandbox.scratch()
    fake = FakeDocker()
    identity = patched_prepare(fake, directory)
    saved = json.loads((directory / 'image.json').read_text(encoding='utf-8'))
    assert saved == identity and saved['image_id'] == IMAGE_ID and saved['base_digest'] == BASE_DIGEST
    assert {'schema', 'image_id', 'image_tag', 'base_ref', 'base_digest', 'base_id', 'platform',
            'dockerfile_sha256', 'resolved_utc'} <= set(saved)
    assert [call[1] for call in fake.calls][:2] == ['pull', 'image'] and any(call[1] == 'build' for call in fake.calls)
    assert not [path for path in directory.iterdir() if path.name.startswith('image-context-')]
    report('image-build-path-writes-the-identity-record', 'passed')

    _, directory = sandbox.scratch()
    try:
        patched_prepare(FakeDocker(fail='build'), directory)
    except linux.Refusal as error:
        assert error.reason_code == 'image_build_failed', error.reason_code
    else:
        raise AssertionError('failed build was accepted')
    assert not (directory / 'image.json').exists()
    report('image-build-failure-is-a-coded-refusal', 'passed')

    # Exit status and the preflight handler.
    canned = {'unavailable': {'status': 'unavailable', 'reason_code': 'preflight_blocked'},
              'failed': {'status': 'executed', 'exit_status': 1},
              'passed': {'status': 'executed', 'exit_status': 0}}
    for label, expected in (('unavailable', 1), ('failed', 1), ('passed', 0)):
        with patched(_run=lambda *args, _r=canned[label]: _r):
            _, status = linux.run(REF, 'x', 'x/y.json')
        assert (status != 0) == bool(expected), (label, status)
    with patched(run=lambda *args, **kwargs: (canned['unavailable'], 1)):
        assert linux.main(['run', '--ref', REF, '--scratch', 'x', '--record', 'x/y.json']) == 1
    report('unavailable-record-gives-nonzero-status', 'passed')
    report('executed-record-with-failing-check-gives-nonzero-status', 'passed')
    report('executed-record-with-zero-check-gives-zero-status', 'passed')

    def broken(ref, toolchain):
        raise KeyError('programming error')
    name, _ = sandbox.scratch()
    try:
        with patched(ROOT=sandbox.root, preflight=broken):
            linux.run(REF, name, name + '/final.json')
    except KeyError:
        pass
    else:
        raise AssertionError('a programming error was recorded as preflight_blocked')
    report('preflight-programming-error-escapes-run', 'passed')
    return sandbox


def envelope_for(check):
    runtime = {'schema': 1, 'ref': REF, 'platform': 'linux/amd64', 'uname_machine': 'x86_64', 'exit_status': 1,
               'tools': {'gcc': 'gcc 13', 'cmake': 'cmake 3', 'python': 'Python 3'},
               'check_json_b64': base64.b64encode(json.dumps(check).encode()).decode(), 'junit_b64': None}
    return b'P18PORTABLE:' + base64.b64encode(json.dumps(runtime).encode())


def timeout_controls(tmp, sandbox):
    # The container raises the test stage bound only through the check's own bounded variable, and the outer bound covers it.
    assert 'export DREAMBLAST_TESTS_TIMEOUT_SECONDS=%d\n' % linux.CONTAINER_TESTS_TIMEOUT_SECONDS in linux._CONTAINER_SCRIPT
    assert 240 <= linux.CONTAINER_TESTS_TIMEOUT_SECONDS <= 900
    assert linux.CONTAINER_BOUND_SECONDS >= 3 * 240 + linux.CONTAINER_TESTS_TIMEOUT_SECONDS + 60
    assert 'CONTAINER_BOUND_SECONDS' in __import__('inspect').getsource(linux._run)
    report('container-raises-only-the-tests-bound-and-the-outer-bound-covers-it', 'passed')

    # The recorded bound is part of the identity check: absent or whole seconds within the check's own range.
    base = {'tier': 'portable', 'outcome': 'failed'}
    for value in (240, 600, 900):
        linux._check_identity(dict(base, tests_timeout_seconds=value), False)
    linux._check_identity(base, False)
    for bad in (901, 239, 179, True, '600', 600.0, None):
        try:
            linux._check_identity(dict(base, tests_timeout_seconds=bad), False)
        except linux.Refusal as error:
            assert 'tests timeout' in str(error), str(error)
        else:
            raise AssertionError('recorded tests bound accepted: %r' % (bad,))
    report('check-identity-caps-the-recorded-tests-bound', 'passed')

    # A check report without its JUnit file names the stage that stopped, never a bare invalid-evidence code.
    for label, check, code, fragments in (
            ('check-without-junit-records-the-stage-timeout',
             {'tier': 'portable', 'outcome': 'failed', 'failure_stage': 'tests', 'tests_timeout_seconds': 600,
              'error': 'TimeoutExpired: Command timed out after 599.99 seconds'},
             'container_timeout', ('stage tests', '600 s bound', 'no JUnit')),
            ('check-without-junit-records-its-failure-stage',
             {'tier': 'portable', 'outcome': 'failed', 'failure_stage': 'build', 'error': 'RuntimeError: build command failed'},
             'invalid_runtime_evidence', ('stage build', 'no JUnit'))):
        fake = FakeDocker()
        fake.envelope = envelope_for(check)
        name, _ = sandbox.scratch()
        with patched(ROOT=sandbox.root, bounded_process=fake, preflight=lambda ref, toolchain: PREFLIGHT_RECORD,
                     _git_bundle=lambda ref, path: (path.write_bytes(b'bundle'), {'bytes': 6, 'sha256': '0' * 64, 'head': ref})[1]):
            record, status = linux.run(REF, name, name + '/final.json', rebuild=True)
        assert record['status'] == 'unavailable' and record['reason_code'] == code and status == 1, record
        assert all(fragment in record['reason'] for fragment in fragments), record['reason']
        assert fake.run_timeout == linux.CONTAINER_BOUND_SECONDS, fake.run_timeout
        report(label, 'passed')


def junit_controls(tmp):
    def write(name, text):
        path = tmp / name
        path.write_text(text, encoding='utf-8')
        return path

    duplicated = list(PORTABLE)
    duplicated[1] = duplicated[0]
    refused('junit-duplicated-case-name', 'portable JUnit evidence is invalid', linux._junit_summary,
            write('duplicate.junit.xml', junit_text(names=duplicated)))
    renamed = list(PORTABLE)
    renamed[0] = renamed[0] + '_renamed'
    refused('junit-renamed-case', 'portable JUnit evidence is invalid', linux._junit_summary,
            write('renamed.junit.xml', junit_text(names=renamed)))
    refused('junit-skipped-case-with-clean-totals', 'failed/skipped case', linux._junit_summary,
            write('skipped.junit.xml', junit_text(skipped_child=True)))
    summary = linux._junit_summary(write('real.junit.xml', junit_text()))
    assert summary == {'tests': len(PORTABLE), 'skipped': 0, 'failures': 0, 'errors': 0}, summary
    report('junit-real-shape-passes-the-shared-validator', 'passed')


def mutant_table_controls():
    # GCC 13 warns about a guarded statement followed by another statement on the same line, and the mutation lane
    # refuses any mutant that compiles with a warning, so no replacement may have that shape.
    spec = importlib.util.spec_from_file_location('float_mutation_lane_table', ROOT / 'tests/test_float_mutation_lane.py')
    lane = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(lane)
    guarded_then_more = re.compile(r'^\s*(?:else\s+)?(?:if\s*\(.*\)|else)\s+(?!\{)[^;{}]*;[ \t]+\S')

    def offending_lines(text):
        return [line for line in text.splitlines() if guarded_then_more.match(line)]

    # The rule is judged on the text a mutant really produces: every line the replacement touches, with the Core text that
    # follows the anchor on its last line, not only the start of the replacement.
    core = ''.join((ROOT / 'src' / name).read_text(encoding='utf-8') for name in sorted(path.name for path in (ROOT / 'src').iterdir()
                                                                                         if path.suffix in ('.c', '.h')))
    offenders = []
    for row in lane.MUTATIONS:
        assert core.count(row[1]) == 1, 'a mutant anchor is not exactly once in the Core: ' + row[0]
        start = core.index(row[1])
        mutated = core[:start] + row[2] + core[start + len(row[1]):]
        first = mutated.rfind('\n', 0, start) + 1
        end = mutated.find('\n', start + len(row[2]))
        touched = mutated[first:end if end >= 0 else len(mutated)]
        if offending_lines(touched):
            offenders.append(row[0])
    assert not offenders, 'mutant replacements put a statement after a guarded one on the same line: %s' % offenders
    assert offending_lines('if (a) return 0U; if (b) return a;'), 'the line rule no longer detects its own target'
    assert offending_lines('    x = 1U;\n    if (a) return 0U; y = 2U;\n    z = 3U;'), 'the rule misses a later line of a multi-line text'
    assert offending_lines('    else b = 1U; c = 2U;') and not offending_lines('    if (a) {\n        b = 1U; c = 2U;\n    }'), 'else form or braces misjudged'
    report('mutant-replacements-keep-a-guarded-statement-alone-on-its-line', 'passed')


def patched_prepare(fake, directory):
    with patched(bounded_process=fake):
        return linux._prepare_image(directory, rebuild=True)


def main():
    import tempfile
    with tempfile.TemporaryDirectory(prefix='dreamblast-linux-contract-') as directory:
        tmp = Path(directory)
        good = valid_fixture(tmp)
        assert linux.validate_record(good, REF, tmp)['status'] == 'executed'

        wrong_ref = dict(good, ref='f' * 40)
        refused('wrong-source-ref', 'source commit differs', linux.validate_record, wrong_ref, REF, tmp)

        wrong_arch = dict(good, platform='linux/arm64', uname_machine='aarch64')
        refused('wrong-target-architecture', 'must be linux/amd64', linux.validate_record, wrong_arch, REF, tmp)

        missing_image = dict(good, image={'base_ref': 'ubuntu:24.04', 'base_id': BASE_ID, 'base_digest': BASE_DIGEST})
        refused('missing-image-identity', 'image content ID', linux.validate_record, missing_image, REF, tmp)

        missing_tool = dict(good, tools={'gcc': 'gcc 13', 'cmake': 'cmake 3.28'})
        refused('missing-tool-identity', 'Python', linux.validate_record, missing_tool, REF, tmp)

        check_path = tmp / good['check_file']
        junit_path = tmp / good['junit_file']
        skipped = json.loads(check_path.read_text(encoding='utf-8'))
        skipped['executed'] = []
        check_path.write_text(json.dumps(skipped), encoding='utf-8')
        good['check_sha256'] = linux.sha256_file(check_path)
        refused('empty-portable-evidence', 'executed suites', linux.validate_record, good, REF, tmp)
        skipped['executed'] = list(PORTABLE)
        check_path.write_text(json.dumps(skipped), encoding='utf-8')
        good['check_sha256'] = linux.sha256_file(check_path)
        junit_path.write_text(junit_text(skip_first=True), encoding='utf-8')
        good['junit_sha256'] = linux.sha256_file(junit_path)
        refused('skipped-portable-test', 'nonpassing test count', linux.validate_record, good, REF, tmp)

        unavailable = {
            'schema': 1, 'status': 'unavailable', 'ref': REF,
            'reason_code': 'docker_daemon_unavailable', 'reason': 'Docker daemon did not respond',
        }
        assert linux.validate_record(unavailable, REF, tmp)['status'] == 'unavailable'
        refused('unavailable-without-reason', 'named reason', linux.validate_record,
                dict(unavailable, reason=''), REF, tmp)
        refused('malformed-container-envelope', 'evidence envelope', linux._parse_runtime_output,
                b'container exited before returning its report')

        argv = linux.docker_run_argv(IMAGE_ID, 'dreamblast-phase18-test', '0123456789abcdef')
        assert '--network' in argv and argv[argv.index('--network') + 1] == 'none'
        assert '--pull=never' in argv
        assert '--mount' not in argv and '--volume' not in argv and '--tmpfs' not in argv and '-v' not in argv
        assert not any(argument.startswith('/var/run/docker.sock') for argument in argv)
        report('runtime-container-is-offline-and-unmounted', 'passed')

        build_env = linux.buildx_environment(tmp / 'task-scratch')
        assert Path(build_env['BUILDX_CONFIG']).resolve().is_relative_to((tmp / 'task-scratch').resolve())
        report('buildx-state-is-task-owned', 'passed')

        private_path = '/' + 'Users' + '/' + 'private-user' + '/.docker/buildx/activity/state'
        preflight = {
            'phase_entry_ref': REF, 'core_lines': 1, 'core_line_limit': 2517,
            'core_source_count': 1, 'core_inputs_sha256': 'e' * 64,
            'retained_toolchain': {'gcc_archive': {'name': 'gcc.tar.xz', 'bytes': 1, 'sha512': 'f' * 128}, 'toolchain_tools': {}},
            'reviewed_inputs': {'files': [], 'vector_entries': 167, 'retained_vector_files': 167},
            'durations_seconds': {},
        }
        rendered = linux._preflight_markdown(preflight, 'write denied at ' + private_path)
        assert private_path not in rendered and '<user-home>' in rendered
        report('preflight-hides-host-paths', 'passed')

        head = subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=ROOT, capture_output=True,
                              text=True, timeout=10, check=True).stdout.strip()
        bundle_path = tmp / 'selected.bundle'
        bundle = linux._git_bundle(head, bundle_path)
        assert bundle['head'] == head and bundle['bytes'] == bundle_path.stat().st_size
        checkout = tmp / 'bundle-checkout'
        subprocess.run(['git', 'clone', '--quiet', '--no-checkout', str(bundle_path), str(checkout)], cwd=ROOT,
                       capture_output=True, text=True, timeout=20, check=True)
        subprocess.run(['git', '-C', str(checkout), 'checkout', '--quiet', '--detach', head], cwd=ROOT,
                       capture_output=True, text=True, timeout=10, check=True)
        cloned_head = subprocess.run(['git', '-C', str(checkout), 'rev-parse', 'HEAD'], cwd=ROOT,
                                     capture_output=True, text=True, timeout=10, check=True).stdout.strip()
        assert cloned_head == head
        report('source-bundle-default-checkout-matches-selected-commit', 'passed')

        sandbox = route_controls(tmp)
        junit_controls(tmp)
        timeout_controls(tmp, sandbox)
        mutant_table_controls()

    # The printed total is the number of control lines actually reported, never a typed literal.
    assert len(PRINTED) == len(set(PRINTED)), 'duplicate control names'
    print('PASS linux portable controls: %d' % len(PRINTED))


if __name__ == '__main__':
    main()
