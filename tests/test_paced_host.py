"""Portable controls for the paced native lane driver: synthetic records only, no app is ever launched.

Every control builds a record that is exactly valid, damages one thing and asserts that the driver names
that thing. Controls are counted: the PASS line prints how many of them were rejected out of how many ran.
"""
import copy
import importlib.util
import json
import os
from pathlib import Path
import runpy
import signal
import subprocess
import sys
import tempfile
import threading
import time
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('paced_host_driver_under_test', ROOT / 'tools/check_paced_host.py')
driver = importlib.util.module_from_spec(spec)
spec.loader.exec_module(driver)
qualify_spec = importlib.util.spec_from_file_location('paced_qualifier_under_test', ROOT / 'tools/qualify_paced.py')
qualifier = importlib.util.module_from_spec(qualify_spec)
qualify_spec.loader.exec_module(qualifier)

RUN, PID = 'a' * 32, 4321
CORE = 'dreamblast-' + 'c' * 64
IMAGE, EXECUTABLE, MANIFEST = 'd' * 64, 'e' * 64, 'f' * 64
BYTES = 1552
FIRST_TICK_RETIRED = 5304
PERIOD = 4112
EXPECTED_QUALIFIER_CONTROLS = 34


class Counted:
    total = 0
    rejected = 0
    problems = []


class QualifierCounted:
    total = 0
    rejected = 0


def reject(name, errors, fragment):
    """A control passes only when the driver refuses it and the refusal names the damaged thing."""
    Counted.total += 1
    if any(fragment in text for text in errors):
        Counted.rejected += 1
    else:
        Counted.problems.append(name + ': expected ' + repr(fragment) + ' in ' + repr(errors))


def row(tick):
    sampled = driver.JOURNEY_SAMPLED[tick - 1] if tick <= 19 else driver.NEUTRAL
    return [tick, sampled, FIRST_TICK_RETIRED + PERIOD * (tick - 1) + (2 if sampled == driver.PRESSED else 0)]


def observation(name, status='passed', reason='none', ticks=None, pixel=0):
    tick, sampled, retired = ticks if ticks else (0, 0, 0)
    return {'name': name, 'status': status, 'reason': reason, 'tick': tick, 'sampled': sampled, 'busy': 0,
        'retired': retired, 'pixel': pixel}


def base_report(mode, status='passed', exit_code=0):
    return {'schema': 1, 'run_id': RUN, 'pid': PID, 'mode': mode, 'status': status, 'exit_code': exit_code,
        'api_revision': driver.API_REVISION, 'build_id': CORE, 'image_sha256': IMAGE, 'image_bytes': BYTES,
        'executable_sha256': EXECUTABLE, 'window_visible': True, 'window_key': False, 'application_active': False,
        'responder_calls': 0, 'queued_events': 0, 'dispatched_events': 0, 'reset_count': 0, 'draw_count': 40,
        'ticks': [], 'observations': [], 'failures': [], 'preflight': [],
        'own_window': dict(driver.BACKGROUND_OWN_WINDOW)}


def journey_report(own=False):
    report = base_report('own-window' if own else 'positive')
    ticks = [row(t) for t in range(1, driver.FIRST_LAP_TICKS + 1)]
    ticks.append([1, driver.NEUTRAL, ticks[0][2]])
    press, release = ('os-press', 'os-release') if own else ('responder-press', 'responder-release')
    marks = [('tick-progress', ticks[17], driver.GREEN), ('released', ticks[2], driver.GREEN),
        (press, ticks[3], driver.RED), (release, ticks[5], driver.GREEN),
        ('cached-draw', ticks[17], driver.GREEN), ('reset', ticks[18], driver.GREEN)]
    report['ticks'] = ticks
    report['observations'] = [observation(name, ticks=at, pixel=pixel) for name, at, pixel in marks]
    if own:
        report['observations'].append(observation('own-window-events'))
        report.update(window_key=True, application_active=True, queued_events=3, dispatched_events=3,
            reset_count=1, own_window={'authorised': True, 'status': 'passed', 'reason': 'none'},
            preflight=[{'event': name, 'visible': True, 'active': True, 'key': True, 'first_responder': True,
                'events_before': index, 'passed': True} for index, name in enumerate(('space-down', 'space-up', 'r-reset'))])
    else:
        report['observations'].append(observation('own-window-events', 'unavailable', 'not-authorised'))
        report.update(responder_calls=3, dispatched_events=3, reset_count=1)
    return report


def control_report(mode):
    reason = dict(driver.CONTROLS)[mode]
    report = base_report(mode, 'expected_failure', 1)
    first, second = row(1), row(2)
    report['failures'] = [reason]
    if mode == 'wrong-pixel':
        report['ticks'] = [first]
        report['observations'] = [observation('tick-progress', ticks=first, pixel=driver.GREEN),
            observation('cached-draw', 'failed', reason, first, driver.GREEN)]
    elif mode == 'missing-output':
        report['ticks'] = [first, second]
        report['observations'] = [observation('tick-progress', ticks=first, pixel=driver.GREEN),
            observation('missing-output', 'failed', reason, second, 0)]
    else:
        report['ticks'] = [first, second]
        report['observations'] = [observation('tick-progress', ticks=first, pixel=driver.GREEN),
            observation('responder-press', 'failed', reason, second, driver.GREEN)]
        report.update(responder_calls=1, dispatched_events=1)
    return report


def own_window_unavailable_report():
    report = base_report('own-window', 'unavailable', 77)
    report.update(window_visible=True, own_window={'authorised': True, 'status': 'unavailable', 'reason': 'preflight-failed'},
        observations=[observation('own-window-events', 'unavailable', 'preflight-failed')],
        preflight=[{'event': 'space-down', 'visible': True, 'active': False, 'key': False, 'first_responder': False,
            'events_before': 0, 'passed': False}])
    return report


def identity():
    core = {name: format(index, '064x') for index, name in enumerate(driver.CORE_FILES, 1)}
    host = {name: format(index + 100, '064x') for index, name in enumerate(driver.PACED_HOST_INPUTS, 1)}
    return {'core_identity': CORE, 'check_run_id': 'b' * 32, 'check_sha256': '1' * 64, 'core_source_files': core,
        'core_source_sha256': driver._manifest_digest(core), 'host_source_files': host,
        'host_source_sha256': driver._manifest_digest(host), 'manifest_sha256': MANIFEST, 'image_sha256': IMAGE,
        'image_bytes': BYTES, 'host_executable_sha256': '2' * 64, 'selftest_executable_sha256': EXECUTABLE,
        'sdk_archive_sha256': '3' * 64, 'core_archive_sha256': '4' * 64, 'installed_package_sha256': '5' * 64}


def stage(mode, report):
    category = 'FOREGROUND_UNAVAILABLE' if report['status'] == 'unavailable' else 'PASS'
    return {'name': 'native-' + mode, 'category': category, 'exit_code': report['exit_code'], 'pid': report['pid'],
        'launch_method': 'direct-executable', 'background_requested': mode != 'own-window',
        'process_group': report['pid'], 'owned_executable_observed': True,
        'launched_executable_sha256': EXECUTABLE}


def record(kind):
    base = {'schema': 2, 'run_id': RUN, 'status': 'passed', 'launch_method': 'direct-executable',
        'identity': identity(), 'durations_seconds': {'total': 1.0},
        'limits': {'child_timeout_seconds': 60, 'output_bytes': 262144}, 'own_window': dict(driver.BACKGROUND_OWN_WINDOW)}
    if kind == 'controls':
        reports = {mode: control_report(mode) for mode, _ in driver.CONTROLS}
        return {**base, 'action': 'verify-controls', 'reports': reports,
            'stages': [stage(mode, value) for mode, value in reports.items()]}
    report = journey_report(kind == 'own-window')
    action = 'verify-own-window' if kind == 'own-window' else 'verify-positive'
    if kind == 'own-window':
        base['own_window'] = dict(report['own_window'])
    mode = 'own-window' if kind == 'own-window' else 'positive'
    return {**base, 'action': action, 'report': report, 'stages': [stage(mode, report)]}


def expectation(value):
    ident = value['identity']
    return {'core_identity': ident['core_identity'], 'check_run_id': ident['check_run_id'], 'check_sha256': ident['check_sha256'],
        'core_source_files': dict(ident['core_source_files']),
        'host_source_files': dict(ident['host_source_files']), 'manifest_sha256': MANIFEST, 'image_sha256': IMAGE,
        'image_bytes': BYTES, 'trace': {'ticks': [1, 4, 7, 9, 17], 'retired': [FIRST_TICK_RETIRED, 1, 2, 3, 4]}}


def verdict(value, kind, expect=None):
    return driver.validate_record(value, expect=expect or expectation(value), kind=kind)


def report_errors(report, mode=None, **overrides):
    arguments = dict(mode=mode or report['mode'], run_id=RUN, pid=PID, build_id=CORE, image_sha256=IMAGE,
        image_bytes=BYTES, executable_sha256=EXECUTABLE)
    arguments.update(overrides)
    return driver.validate_report(report, **arguments)


def unavailable_record():
    """A valid own-window record whose authorised run found its foreground preflight unavailable."""
    value = record('own-window')
    value.update(status='unavailable', own_window=own_window_unavailable_report()['own_window'])
    value['report'] = own_window_unavailable_report()
    value['stages'] = [stage('own-window', value['report'])]
    return value


def baselines():
    """The undamaged shapes must be accepted first, or every rejection below would prove nothing."""
    for kind in ('positive', 'controls', 'own-window'):
        value = record(kind)
        assert verdict(value, kind) == [], (kind, verdict(value, kind))
        assert driver.own_window_status(value) == ('passed' if kind == 'own-window' else 'unavailable'), kind
    # The driver reuses helpers of the shared interactive host driver that carry a leading underscore; a rename there
    # must fail here and not only on a macOS run.
    for name in ('_manifest_digest', '_bounded_child', '_process_image_path', '_run_native', 'launch_services', 'DriverError'):
        assert hasattr(driver.shared, name), 'the shared host driver no longer provides ' + name
    unavailable = unavailable_record()
    assert verdict(unavailable, 'own-window') == [], verdict(unavailable, 'own-window')
    assert driver.own_window_status(unavailable) == 'unavailable'
    with tempfile.TemporaryDirectory(prefix='build-paced-discard-') as folder:
        owned = Path(folder) / 'build-phase14'
        owned.mkdir()
        (owned / 'qualification.json').write_text('{}')
        (owned / 'other.json').write_text('{}')
        assert qualifier.discard_stale(owned / 'other.json') is False and (owned / 'other.json').exists()
        assert qualifier.discard_stale(owned / 'qualification.json') is True and not (owned / 'qualification.json').exists()
        runs = Path(folder) / 'runs'
        runs.mkdir()
        keep, drop = 'a' * 32, 'b' * 32
        for name in (keep, drop, 'not-a-run'):
            (runs / name).mkdir()
        (runs / ('c' * 32)).symlink_to(owned, target_is_directory=True)
        assert driver.prune_runs(runs, {keep}) == 1
        assert (runs / keep).is_dir() and not (runs / drop).exists() and (runs / 'not-a-run').is_dir()
        assert (runs / ('c' * 32)).is_symlink() and (owned / 'other.json').exists()
        # A superseded or failed directory is removed only once it is old; a recent one may belong to a run in flight.
        young, aged = 'd' * 32, 'e' * 32
        for name in (young, aged):
            (runs / name).mkdir()
        os.utime(runs / aged, (time.time() - 3600, time.time() - 3600))
        assert driver.prune_runs(runs, {keep}, min_age=driver.PRUNE_MIN_AGE_SECONDS) == 1
        assert (runs / young).is_dir() and not (runs / aged).exists() and (runs / keep).is_dir()
        assert driver.prune_runs(runs, {keep}, min_age=driver.PRUNE_MIN_AGE_SECONDS, now=time.time() + 7200) == 1
        assert not (runs / young).exists() and (runs / keep).is_dir()
    return unavailable


def record_controls():
    positive = record('positive')

    def damaged(change, kind='positive'):
        value = copy.deepcopy(record(kind))
        change(value)
        return value

    value = damaged(lambda v: v['report']['observations'].pop(4))
    reject('missing observation', verdict(value, 'positive'), 'native semantic observation inventory differs')
    value = damaged(lambda v: v['report']['observations'].insert(6, copy.deepcopy(v['report']['observations'][5])))
    reject('duplicate observation', verdict(value, 'positive'), 'native semantic observation inventory differs')
    value = damaged(lambda v: v['report']['observations'][2].update(status='unavailable', reason='not-authorised'))
    reject('background observation recorded unavailable', verdict(value, 'positive'),
        'responder-press was recorded unavailable and cannot count as passed')

    def forged(v):
        v['report']['own_window'] = {'authorised': False, 'status': 'passed', 'reason': 'none'}
        v['own_window'] = dict(v['report']['own_window'])
    value = damaged(forged, 'own-window')
    reject('own-window passed with authorised false', verdict(value, 'own-window'),
        'own-window passed requires an authorised run')

    def unobserved(v):
        v['report']['dispatched_events'] = 0
    value = damaged(unobserved, 'own-window')
    reject('own-window passed with zero dispatched events', verdict(value, 'own-window'),
        'own-window passed with no dispatched events')
    value = damaged(lambda v: v['report'].update(queued_events=1))
    reject('queued operating-system event in a background mode', verdict(value, 'positive'),
        'operating-system events were queued in a background mode')
    value = positive
    stale = expectation(value)
    stale['core_identity'] = 'dreamblast-' + '0' * 64
    reject('stale core identity', verdict(value, 'positive', stale), 'another Core identity')
    stale = expectation(value)
    stale['host_source_files'][driver.PACED_HOST_INPUTS[3]] = '9' * 64
    reject('stale paced host input hash', verdict(value, 'positive', stale), 'a paced host input changed')
    stale = expectation(value)
    stale['core_source_files'][driver.CORE_FILES[1]] = '8' * 64
    reject('stale Core input hash', verdict(value, 'positive', stale), 'a Core input changed')
    stale = expectation(value)
    stale['check_sha256'] = '6' * 64
    reject('run bound to another canonical check', verdict(value, 'positive', stale), 'another canonical check')
    stale = expectation(value)
    del stale['check_sha256']
    reject('expectation that does not name the canonical check', verdict(value, 'positive', stale), 'another canonical check')
    stale = expectation(value)
    stale['image_sha256'] = '7' * 64
    reject('foreign image digest', verdict(value, 'positive', stale), 'another paced image')
    value = damaged(lambda v: v['reports']['wrong-pixel'].update(failures=['SUPPRESSED_INPUT']), 'controls')
    reject('control with the wrong failure reason', verdict(value, 'controls'), 'exact semantic failure: WRONG_EXPECTED_PIXEL')
    value = damaged(lambda v: v['reports']['missing-output']['observations'][1].update(reason='MISSING_OUTPUT_NOT_SUPPRESSED'), 'controls')
    reject('control observation lacking its named failure', verdict(value, 'controls'), 'lacks its named failure')
    value = damaged(lambda v: v['reports']['suppress-input']['observations'][1].update(pixel=driver.RED), 'controls')
    reject('suppressed input that drew the pressed colour', verdict(value, 'controls'), 'suppressed-input control')
    value = damaged(lambda v: v['report']['ticks'].pop(4))
    reject('skipped tick in the trace', verdict(value, 'positive'), 'one completed tick per update')

    def replay(v):
        v['report']['ticks'][18][2] += 1
    value = damaged(replay)
    reject('reset replay with another retired count', verdict(value, 'positive'), 'did not replay the initial trace')
    value = damaged(lambda v: v['report'].update(executable_sha256='0' * 64))
    reject('foreign executable digest', verdict(value, 'positive'), 'native executable identity differs')
    value = damaged(lambda v: v['report'].update(extra=True))
    reject('unknown report field', verdict(value, 'positive'), 'incomplete or contains unknown fields')
    value = damaged(lambda v: v['report'].update(run_id='b' * 32))
    reject('stale run id', verdict(value, 'positive'), 'stale')
    value = damaged(lambda v: v['stages'][0].update(pid=PID + 1))
    reject('launch stage of another process', verdict(value, 'positive'), 'not attributable')
    value = damaged(lambda v: v.update(launch_method='launchservices'))
    reject('LaunchServices run cannot satisfy direct-launch qualification', verdict(value, 'positive'),
        'approved direct executable launch path')
    value = damaged(lambda v: v['stages'][0].update(launch_method='launchservices'))
    reject('LaunchServices stage cannot satisfy direct-launch qualification', verdict(value, 'positive'),
        'direct launch stage')
    value = damaged(lambda v: v['stages'][0].update(process_group=PID + 1))
    reject('launch stage from another process group', verdict(value, 'positive'), 'direct launch stage')
    value = damaged(lambda v: v['stages'][0].update(background_requested=False))
    reject('background lane marked as foreground launch', verdict(value, 'positive'), 'direct launch stage')
    value = damaged(lambda v: v['report'].update(window_key=True, application_active=True))
    reject('background run that took focus', verdict(value, 'positive'), 'non-key, inactive window')
    value = damaged(lambda v: v['report'].update(status='skipped'))
    reject('skipped status', verdict(value, 'positive'), 'declared exit code')
    value = damaged(lambda v: v['report'].update(exit_code=1))
    reject('passed report declaring a failing exit code', verdict(value, 'positive'), 'declared exit code')
    value = damaged(lambda v: v['report']['ticks'][2].__setitem__(1, driver.PRESSED))
    reject('tick row with another controller word than the literal journey', verdict(value, 'positive'), 'literal input words')
    value = damaged(lambda v: v['report']['observations'][0].update(retired=1))
    reject('observation that disagrees with its tick row', verdict(value, 'positive'), 'does not match its tick')
    value = damaged(lambda v: None)
    odd = expectation(value)
    odd['trace'] = {'ticks': [1, 4, 7, 9, 17], 'retired': [FIRST_TICK_RETIRED + 1, 1, 2, 3, 4]}
    reject('first tick off the measured trace', verdict(value, 'positive', odd), 'measured trace')


def unavailable_is_never_passed(unavailable):
    """Unavailable evidence must never read as passed, and a forged passed summary must not survive validation."""
    for name, value, expected in (('preflight failure', unavailable, 'unavailable'), ('background positive', record('positive'), 'unavailable')):
        Counted.total += 1
        if driver.own_window_status(value) == expected:
            Counted.rejected += 1
        else:
            Counted.problems.append(name + ' counted as passed')
    for name, change in (('own-window record without authorisation', lambda value: value['own_window'].update(authorised=False)),
                         ('own-window record with no dispatched events', lambda value: value['report'].update(dispatched_events=0))):
        forged = record('own-window')
        change(forged)
        Counted.total += 1
        if driver.own_window_status(forged) == 'unavailable':
            Counted.rejected += 1
        else:
            Counted.problems.append(name + ' counted as passed')
    forged = copy.deepcopy(unavailable)
    forged['status'] = 'passed'
    reject('unavailable own-window record relabelled passed', verdict(forged, 'own-window'), 'summary differs')
    forged = copy.deepcopy(unavailable)
    forged['report']['own_window']['status'] = 'passed'
    reject('unavailable report relabelled passed', verdict(forged, 'own-window'), 'unavailable')
    forged = copy.deepcopy(unavailable)
    forged['report']['queued_events'] = 1
    reject('event left queued after the failed preflight', verdict(forged, 'own-window'), 'left queued')


def refused(name, code, call, detail=None):
    """A qualifier control passes only when the qualifier refuses with exactly the named code and, when given, a
    detail that names the damaged field, so a different refusal of the same code cannot stand in for it."""
    QualifierCounted.total += 1
    try:
        call()
    except qualifier.Refusal as error:
        if error.code == code and (detail is None or detail in error.detail):
            QualifierCounted.rejected += 1
        else:
            Counted.problems.append(name + ': refused with ' + error.code + ': ' + error.detail + ' instead of ' + code +
                (' naming ' + repr(detail) if detail else ''))
    else:
        Counted.problems.append(name + ': was accepted')


def outcome(name, observed, expected):
    """A qualifier control on a returned status or a side effect rather than a refusal."""
    QualifierCounted.total += 1
    if observed == expected:
        QualifierCounted.rejected += 1
    else:
        Counted.problems.append(name + ': observed ' + repr(observed) + ' instead of ' + repr(expected))


def paced_evidence(identity_value, admission):
    trace = qualifier.paced.fixture()['measured_trace']
    stdout = json.dumps({'schema': 1, 'status': 'passed', 'image_bytes': admission['image_bytes'],
        'core_identity': identity_value, 'observations': qualifier.paced.OBSERVATIONS, 'ticks': trace['ticks'],
        'retired': trace['retired'], 'handler_max': trace['handler_max']})
    cases = []
    for lane in ('installed', 'relocated'):
        cases.append({'name': lane, 'status': 'passed', 'core_identity': identity_value, 'exit_code': 0,
            'stdout': stdout, 'stderr': ''})
        for control in ('wrong-pixel', 'unsupported', 'no-tick'):
            cases.append({'name': lane + '-' + control, 'status': 'expected_failure',
                'exit_code': qualifier.CONTROL_EXIT[control], 'stdout': '',
                'stderr': qualifier.CONTROL_REASON[control] + ': synthetic'})
    return {'schema': 1, 'status': 'passed', 'manifest_sha256': admission['manifest_sha256'],
        'image_sha256': admission['image_sha256'], 'cases': cases}


JUNIT = ('<testsuite tests="2" failures="0" errors="0" skipped="%d" disabled="0">'
    '<testcase name="one" time="0.1" status="run"/><testcase name="two" time="0.1" status="run">%s</testcase></testsuite>')


def qualifier_controls():
    """One control for each refusal path of the qualifier, on synthetic inputs and the undamaged baselines first."""
    required = ['one', 'two']
    artifacts = {'verification_source:x': '1' * 64}
    admission = {'manifest_sha256': MANIFEST, 'image_sha256': IMAGE, 'image_bytes': BYTES}

    def check(**changes):
        value = {'schema': 1, 'tier': 'full', 'outcome': 'passed', 'configuration': 'Release', 'build_identity': CORE,
            'run_id': 'a' * 32, 'executed': list(required), 'artifacts': dict(artifacts)}
        value.update(changes)
        return value

    def validate(value):
        return lambda: qualifier.validate_check(value, label='Release', configuration='Release', identity=CORE,
            required=required, artifacts=artifacts)

    def side(identity_value, image):
        return {'build_identity': identity_value, 'paced_guest': {'manifest_sha256': MANIFEST, 'image_sha256': image,
            'observations': sorted(qualifier.PACED_CASES)}}

    with tempfile.TemporaryDirectory(prefix='build-paced-qualifier-') as folder:
        folder = Path(folder)
        evidence = folder / 'evidence'
        evidence.mkdir()
        record_value = paced_evidence(CORE, admission)
        qualifier.common.write(evidence / 'paced-controls.json', record_value)
        block = {'manifest_sha256': MANIFEST, 'image_sha256': IMAGE, 'observations': sorted(qualifier.PACED_CASES),
            'controls_sha256': qualifier.common.sha(evidence / 'paced-controls.json')}
        junit = folder / 'ctest.xml'
        junit.write_text(JUNIT % (0, ''))
        valid = record('positive')
        expect = expectation(valid)
        validate(check())()
        qualifier.validate_pair(side(CORE, IMAGE), side('dreamblast-' + 'b' * 64, IMAGE))
        qualifier.validate_evidence_copy(evidence, block, identity=CORE, image_bytes=BYTES, admission=admission, label='Release')
        qualifier.validate_junit(junit, required, 'Release')
        qualifier.validate_native('positive', valid, expect)
        qualifier.validate_native('controls', record('controls'), expect)
        qualifier.validate_native('own-window', record('own-window'), expect)

        # One canonical check, damaged in one field at a time: the refusal names that field.
        refused('check with another schema', 'stale_check', validate(check(schema=2)), 'unknown schema')
        refused('check that did not pass', 'stale_check', validate(check(outcome='failed')), 'did not pass')
        refused('check of another configuration', 'configuration_mismatch', validate(check(configuration='Debug')), 'expected Release')
        refused('check naming another build identity', 'identity_mismatch',
            validate(check(build_identity='dreamblast-' + '0' * 64)), 'another build identity')
        refused('check without a run id', 'stale_check', validate(check(run_id='run-one')), 'no run id')
        refused('check that executed fewer suites', 'stale_check', validate(check(executed=['one'])), 'exactly the full inventory')
        refused('check that executed one suite twice', 'stale_check', validate(check(executed=['one', 'one'])), 'exactly the full inventory')
        refused('check of changed artifacts', 'stale_check', validate(check(artifacts={'verification_source:x': '2' * 64})),
            'no longer matches')

        # The paced block of a check: its case inventory and its binding to the current admission.
        qualifier.validate_block({'paced_guest': dict(block)}, admission, 'Release')

        def damaged_block(**changes):
            return lambda: qualifier.validate_block({'paced_guest': {**block, **changes}}, admission, 'Release')
        refused('paced block with a missing case', 'missing_evidence',
            damaged_block(observations=sorted(qualifier.PACED_CASES)[:-1]), 'case inventory differs')
        refused('paced block of another image', 'stale_check', damaged_block(image_sha256='9' * 64), 'another paced manifest or image')
        refused('paced block of another manifest', 'stale_check', damaged_block(manifest_sha256='8' * 64), 'another paced manifest or image')

        # The evidence copy of a configuration: its digest, its admission, its eight cases and their reasons.
        def copy_check(changed, name):
            """Writes one damaged evidence copy with a consistent digest, so only the damaged field can refuse it."""
            value = paced_evidence(CORE, admission)
            changed(value)
            directory = folder / name
            directory.mkdir()
            qualifier.common.write(directory / 'paced-controls.json', value)
            own = {**block, 'controls_sha256': qualifier.common.sha(directory / 'paced-controls.json')}
            return lambda: qualifier.validate_evidence_copy(directory, own, identity=CORE, image_bytes=BYTES,
                admission=admission, label='Release')
        copy_check(lambda value: None, 'intact')()
        refused('evidence copy differing from the digest in its check', 'missing_evidence', lambda: qualifier.validate_evidence_copy(
            evidence, {**block, 'controls_sha256': '1' * 64}, identity=CORE, image_bytes=BYTES, admission=admission, label='Release'),
            'differs from the digest')
        refused('evidence copy of another manifest', 'stale_check',
            copy_check(lambda value: value.update(manifest_sha256='8' * 64), 'manifest'), 'another admission')
        refused('evidence copy that did not pass', 'stale_check',
            copy_check(lambda value: value.update(status='failed'), 'status'), 'another admission')
        refused('evidence copy with seven cases', 'missing_evidence',
            copy_check(lambda value: value['cases'].pop(), 'seven'), 'exactly the eight cases')
        refused('evidence copy with a repeated case name', 'missing_evidence',
            copy_check(lambda value: value['cases'].__setitem__(-1, dict(value['cases'][0])), 'repeated'), 'exactly the eight cases')
        refused('evidence copy of a positive on another Core', 'identity_mismatch',
            copy_check(lambda value: value['cases'][0].update(core_identity='dreamblast-' + '0' * 64), 'core'), 'another Core configuration')
        refused('evidence copy whose no-tick control exited normally', 'missing_evidence',
            copy_check(lambda value: next(case for case in value['cases'] if case['name'] == 'installed-no-tick').update(exit_code=0), 'exit'),
            'lacks its named reason')
        refused('evidence copy whose control gave another reason', 'missing_evidence',
            copy_check(lambda value: next(case for case in value['cases'] if case['name'] == 'relocated-wrong-pixel').update(
                stderr='harness_error: synthetic'), 'reason'), 'lacks its named reason')

        refused('portable check.json', 'tier_not_full', validate(check(tier='portable')))
        refused('identical Release and sanitizer identities', 'identity_mismatch',
            lambda: qualifier.validate_pair(side(CORE, IMAGE), side(CORE, IMAGE)))
        refused('paced digests differing between configurations', 'configuration_mismatch',
            lambda: qualifier.validate_pair(side(CORE, IMAGE), side('dreamblast-' + 'b' * 64, '9' * 64)))
        (evidence / 'paced-controls.json').unlink()
        refused('missing paced evidence copy', 'missing_evidence', lambda: qualifier.validate_evidence_copy(
            evidence, block, identity=CORE, image_bytes=BYTES, admission=admission, label='Release'))
        junit.write_text(JUNIT % (1, '<skipped/>'))
        refused('skipped JUnit case', 'missing_evidence', lambda: qualifier.validate_junit(junit, required, 'Release'))
        stale = copy.deepcopy(valid)
        stale['identity']['core_identity'] = 'dreamblast-' + '0' * 64
        refused('stale native core identity', 'identity_mismatch', lambda: qualifier.validate_native('positive', stale, expect))
        forged = copy.deepcopy(record('own-window'))
        forged['report']['own_window'] = {'authorised': False, 'status': 'passed', 'reason': 'none'}
        forged['own_window'] = dict(forged['report']['own_window'])
        refused('own-window passed without authorisation', 'unavailable_counted',
            lambda: qualifier.validate_native('own-window', forged, expect))
        unavailable = copy.deepcopy(valid)
        unavailable['report']['observations'][3].update(status='unavailable', reason='not-authorised')
        refused('background observation recorded unavailable', 'unavailable_counted',
            lambda: qualifier.validate_native('positive', unavailable, expect))

        # The own-window status is passed only for an authorised, current run that delivered events.
        def own_window_for(value):
            latest = {} if value is None else {'own_window': 'build-phase14/native/runs/' + 'a' * 32 + '/record.json'}
            with mock.patch.object(qualifier, 'record_path', return_value=Path('record.json')), \
                    mock.patch.object(qualifier, 'read_json', return_value=value):
                return qualifier.own_window(latest, expect)
        assert own_window_for(record('own-window'))[0] == 'passed'
        outcome('own-window without a recorded run', own_window_for(None)[0], 'unavailable')
        outcome('own-window whose preflight was unavailable', own_window_for(unavailable_record())[0], 'unavailable')
        stale_window = record('own-window')
        stale_window['identity']['core_identity'] = 'dreamblast-' + '0' * 64
        outcome('own-window recorded on another Core', own_window_for(stale_window), ('unavailable', 'a stale own-window record was ignored'))
        refused('own-window passed without authorisation', 'unavailable_counted', lambda: own_window_for(forged))

        # A refusal never leaves an earlier passing qualification record behind, however the failure arrives.
        def main_with(error):
            output = folder / 'build-phase14' / 'qualification.json'
            output.parent.mkdir(exist_ok=True)
            output.write_text('{}')
            with mock.patch.object(qualifier, 'qualify', side_effect=error), mock.patch.object(sys, 'stderr', new=open(os.devnull, 'w')):
                try:
                    code = qualifier.main(['--release', 'a', '--sanitizer', 'b', '--output', str(output)])
                except Exception as raised:
                    code = type(raised).__name__
            return code, output.exists()
        outcome('qualification refused', main_with(qualifier.Refusal('stale_check', 'synthetic')), (1, False))
        outcome('qualification failed on unreadable evidence', main_with(OSError('synthetic')), (1, False))
        outcome('qualification failed unexpectedly', main_with(AttributeError('synthetic')), ('AttributeError', False))


def process_controls():
    with tempfile.TemporaryDirectory(prefix='build-paced-fake-') as folder:
        folder = Path(folder)
        def silent(name, executable, arguments, timeout, *, background):
            return {'name': name, 'launch_method': 'direct-executable', 'category': 'PASS', 'exit_code': 0,
                'pid': 4242, 'background_requested': background,
                'process_group': 4242, 'owned_executable_observed': True,
                'launched_executable_sha256': EXECUTABLE, 'output_tail': ''}

        Counted.total += 1
        try:
            with mock.patch.object(driver, '_launch_direct', side_effect=silent):
                driver._run_app('native-positive', folder, folder, folder, RUN, 'positive', 5,
                    identity(), {'stages': []})
        except driver.DriverError as error:
            if error.category == 'MISSING_OUTPUT':
                Counted.rejected += 1
            else:
                Counted.problems.append('successful empty launch reported ' + error.category)
        else:
            Counted.problems.append('a successful launch without a report was accepted')

        def startup_only(name, executable, arguments, timeout, *, background):
            stage = silent(name, executable, arguments, timeout, background=background)
            stage['exit_code'] = -6
            report_index = arguments.index('--report') + 1
            Path(arguments[report_index]).write_text(driver.json.dumps({'status': 'running', 'run_id': RUN,
                'pid': 4242, 'executable_sha256': EXECUTABLE}))
            return stage

        Counted.total += 1
        try:
            with mock.patch.object(driver, '_launch_direct', side_effect=startup_only):
                driver._run_app('native-startup-only', folder, folder, folder, RUN, 'positive', 5,
                    identity(), {'stages': []})
        except driver.DriverError as error:
            if error.category == 'NATIVE_LAUNCH' and 'before its startup handshake' in str(error):
                Counted.rejected += 1
            else:
                Counted.problems.append('startup-only report was classified as ' + error.category)
        else:
            Counted.problems.append('startup-only report was accepted as a completed run')

        def forged_report(name, executable, arguments, timeout, *, background):
            stage = silent(name, executable, arguments, timeout, background=background)
            value = journey_report()
            value.update(queued_events=2, pid=4242)
            report_index = arguments.index('--report') + 1
            Path(arguments[report_index]).write_text(driver.json.dumps(value))
            return stage

        Counted.total += 1
        try:
            with mock.patch.object(driver, '_launch_direct', side_effect=forged_report):
                driver._run_app('native-forged', folder, folder, folder, RUN, 'positive', 5,
                    {**identity(), 'core_identity': CORE}, {'stages': []})
        except driver.DriverError as error:
            if error.category == 'NATIVE_ORACLE' and 'queued' in str(error):
                Counted.rejected += 1
            else:
                Counted.problems.append('forged report reported ' + error.category + ': ' + str(error))
        else:
            Counted.problems.append('a forged report was accepted')


def stat_state(text):
    """Return zombie for a /proc stat text whose state field is Z, alive for any other state, unavailable if malformed."""
    tail = text.rpartition(')')[2].split()
    if not tail or len(tail[0]) != 1:
        return 'unavailable'
    return 'zombie' if tail[0] == 'Z' else 'alive'


def pid_state(pid):
    """One of gone, zombie, alive or unavailable. A zombie only awaits a reaper and counts as gone for the caller."""
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return 'gone'
    except PermissionError:
        pass
    if not os.access('/proc/self/stat', os.R_OK):
        return 'alive'
    try:
        text = Path('/proc/%d/stat' % pid).read_text()
    except FileNotFoundError:
        return 'gone'
    except OSError:
        return 'unavailable'
    return stat_state(text)


def direct_child_gone(state):
    """The driver owns its direct child and must reap it, so only gone counts; an unreaped zombie is a failure."""
    return state == 'gone'


def descendant_gone(state):
    """A reparented descendant may sit as a zombie when the init of a container never reaps it."""
    return state in ('gone', 'zombie')


def unreaped_child_state():
    """The state of a direct child that exited and was not waited for, or None where /proc cannot show it."""
    if not os.access('/proc/self/stat', os.R_OK):
        return None
    child = subprocess.Popen([sys.executable, '-I', '-c', 'pass'])
    try:
        deadline = time.monotonic() + 15.0
        state = pid_state(child.pid)
        while state == 'alive' and time.monotonic() < deadline:
            time.sleep(0.02)
            state = pid_state(child.pid)
        return state
    finally:
        child.wait()


def process_state_control():
    """The zombie-aware gone test still fails for a live process, and an unreaped direct child is still a failure."""
    Counted.total += 1
    parsed = (stat_state('123 (a b) (c)) Z 1 2 3'), stat_state('123 (plain) S 1 2 3'), stat_state('garbage'))
    if parsed != ('zombie', 'alive', 'unavailable'):
        Counted.problems.append('process state parser reported ' + repr(parsed))
        return
    code = ('import signal,sys,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);print("ready",flush=True);'
        'exec("while True:\\n time.sleep(.03)")')
    child = subprocess.Popen([sys.executable, '-c', code], stdout=subprocess.PIPE, text=True)
    try:
        if child.stdout.readline().strip() != 'ready':
            Counted.problems.append('the live-process control child did not start')
            return
        child.terminate()
        time.sleep(0.2)
        while_running = pid_state(child.pid)
        child.kill()
        child.wait()
        after = pid_state(child.pid)
    finally:
        if child.poll() is None:
            child.kill()
            child.wait()
        child.stdout.close()
    unreaped = unreaped_child_state()
    if unreaped is not None and (unreaped != 'zombie' or direct_child_gone(unreaped) or not descendant_gone(unreaped)):
        Counted.problems.append('an unreaped direct child reported %s' % unreaped)
    elif while_running == 'alive' and after == 'gone' and direct_child_gone(after):
        Counted.rejected += 1
    else:
        Counted.problems.append('live process reported %s, reaped process reported %s' % (while_running, after))


def direct_launch_controls():
    """A direct launch must identify the executable and reap its entire owned group on timeout."""
    executable = Path(sys.executable).resolve()

    def image_if_alive(pid):
        try:
            os.kill(pid, 0)
        except ProcessLookupError:
            return None
        return executable

    process_api = driver.shared.launch_services
    with mock.patch.object(process_api, 'process_image_path', side_effect=image_if_alive):
        Counted.total += 1
        stage = driver._launch_direct('direct-launch-probe', executable,
            ['-I', '-c', 'import time; time.sleep(.1)'], 3, background=True)
        if (stage.get('category') == 'PASS' and stage.get('launch_method') == 'direct-executable'
                and stage.get('pid', 0) > 1 and stage.get('launched_executable_sha256') ==
                driver.common.sha(executable, 256 * 1024 * 1024)):
            Counted.rejected += 1
        else:
            Counted.problems.append('direct launch did not attribute the exact executable: ' + repr(stage))

        Counted.total += 1
        timed_out = driver._launch_direct('direct-launch-timeout', executable,
            ['-I', '-c', 'import time; time.sleep(30)'], .2, background=True)
        pid = timed_out.get('pid')
        if timed_out.get('category') == 'TIMEOUT' and isinstance(pid, int) and pid > 1:
            state = pid_state(pid)
            if direct_child_gone(state):
                Counted.rejected += 1
            elif state == 'unavailable':
                Counted.problems.append('UNAVAILABLE: process state of pid %d cannot be read' % pid)
            elif state == 'zombie':
                Counted.problems.append('direct launch timeout left its own child unreaped')
            else:
                Counted.problems.append('direct launch timeout left a live process')
        else:
            Counted.problems.append('direct launch timeout did not name the bounded refusal: ' + repr(timed_out))

    shared = driver.shared
    with tempfile.TemporaryDirectory(prefix='build-paced-owned-') as folder:
        folder = Path(folder)
        pidfile, script = folder / 'descendant.pid', folder / 'leader'
        # The descendant ignores SIGTERM and never exits on its own. The leader records its pid before it exits, so the
        # check below asks whether that exact process is gone and does not depend on how fast the descendant started.
        descendant = ('import signal,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);'
            'exec("while True:\\n time.sleep(.03)")')
        script.write_text('#!' + sys.executable + '\nimport subprocess,sys\nchild=subprocess.Popen([sys.executable,"-c",' + repr(descendant)
            + '])\nopen(' + repr(str(pidfile)) + ',"w").write(str(child.pid))\n')
        script.chmod(0o700)
        report = {'stages': []}
        Counted.total += 1
        descendant_pid = None
        try:
            with mock.patch.object(shared, '_process_image_path', return_value=script.resolve()):
                try:
                    shared._run_native('timeout-probe', script, folder, RUN, 'positive', 1.5,
                        {'executable_sha256': driver.common.sha(script), 'image_sha256': IMAGE}, CORE, report)
                except driver.DriverError as error:
                    category = error.category
                else:
                    category = 'ACCEPTED'
            text = pidfile.read_text() if pidfile.is_file() else ''
            descendant_pid = int(text) if text.isdigit() else None
            gone = False
            state = 'alive'
            deadline = time.monotonic() + 5
            while descendant_pid is not None and time.monotonic() < deadline:
                state = pid_state(descendant_pid)
                if descendant_gone(state):
                    gone = True
                    break
                if state == 'unavailable':
                    break
                time.sleep(0.05)
            if category == 'TIMEOUT' and gone:
                Counted.rejected += 1
            elif state == 'unavailable':
                Counted.problems.append('UNAVAILABLE: process state of the descendant cannot be read')
            else:
                Counted.problems.append('timed-out descendant survived or the timeout was not named: ' + category +
                    ('' if descendant_pid is not None else ' (the descendant pid was never recorded)'))
        finally:
            for item in report['stages']:
                try:
                    os.killpg(item['pid'], signal.SIGKILL)
                except ProcessLookupError:
                    pass
            if descendant_pid is not None:
                try:
                    os.kill(descendant_pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass


def argument_controls():
    """Authorisation is a flag of one action only, and without it nothing is launched."""
    base = ['--build-dir', 'build-p14', '--scratch', 'build-phase14', '--toolchain', 'build-phase9']
    for action in ('build', 'verify-positive', 'verify-controls'):
        Counted.total += 1
        with mock.patch.object(sys, 'stderr', new=open(os.devnull, 'w')):
            try:
                driver.main([action, '--own-window', 'authorised', *base])
            except SystemExit as error:
                if error.code == 2:
                    Counted.rejected += 1
                    continue
        Counted.problems.append(action + ' accepted --own-window authorised')
    Counted.total += 1
    with mock.patch.object(driver, 'run', side_effect=AssertionError('a run was started')), \
            mock.patch.object(sys, 'stdout', new=open(os.devnull, 'w')):
        if driver.main(['verify-own-window', *base]) == 77:
            Counted.rejected += 1
        else:
            Counted.problems.append('verify-own-window without authorisation did not report unavailable')


def revision_controls():
    """A header at revision 7 makes a fresh revision-7 report current and a revision-6 report stale.

    These gate the run through the problems list and are not counted, so the printed ledger line is unchanged."""
    verifier = runpy.run_path(str(ROOT / 'tools/verification.py'))
    current = verifier['header_api_revision']()
    if driver.API_REVISION != current:
        Counted.problems.append('the paced driver does not follow the header revision')
    seven = (ROOT / 'include/dreamblast/dreamblast.h').read_text().replace(
        'DB_API_REVISION UINT32_C(%d)' % current, 'DB_API_REVISION UINT32_C(%d)' % (current + 1), 1)
    fresh, stale = journey_report(), journey_report()
    fresh['api_revision'] = current + 1
    with mock.patch.object(driver, 'API_REVISION', verifier['header_api_revision'](seven)):
        if any('API revision' in text for text in report_errors(fresh)):
            Counted.problems.append('a fresh revision-7 report was refused against a revision-7 header')
        if not any('API revision' in text for text in report_errors(stale)):
            Counted.problems.append('a stale revision report was accepted against a revision-7 header')


def latest_pointer_controls():
    """Concurrent writers each add a different key to one latest pointer; no update may be lost.

    These gate the run through the problems list and are not counted, so the printed ledger line is unchanged."""
    keys = ('positive', 'controls', 'own_window')
    with tempfile.TemporaryDirectory(prefix='build-paced-latest-') as folder, mock.patch.object(driver, 'ROOT', Path(folder)):
        for attempt in range(40):
            scratch = Path(folder) / ('scratch%d' % attempt)
            scratch.mkdir()
            barrier = threading.Barrier(len(keys))
            failures = []

            def writer(key, number):
                try:
                    barrier.wait(timeout=10)
                    driver.write_latest(scratch, key, ('%032x' % (attempt * 10 + number)))
                except BaseException as error:
                    failures.append(repr(error))

            threads = [threading.Thread(target=writer, args=(key, number)) for number, key in enumerate(keys)]
            for thread in threads:
                thread.start()
            for thread in threads:
                thread.join(timeout=20)
            latest = json.loads((scratch / 'native/latest.json').read_text())
            if failures or set(latest) != {'schema', *keys}:
                Counted.problems.append('concurrent latest-pointer writers lost an update on attempt %d: %s %s' % (
                    attempt, sorted(latest), failures))
                return
        if not (scratch / 'native/latest.lock').is_file() or (scratch / 'native/runs/latest.lock').exists():
            Counted.problems.append('the latest-pointer lock file is not in the owned native directory')


def main():
    unavailable = baselines()
    record_controls()
    unavailable_is_never_passed(unavailable)
    process_controls()
    direct_launch_controls()
    process_state_control()
    argument_controls()
    qualifier_controls()
    latest_pointer_controls()
    revision_controls()
    if (Counted.problems or Counted.rejected != Counted.total or Counted.total < 12
            or QualifierCounted.total != EXPECTED_QUALIFIER_CONTROLS or QualifierCounted.rejected != EXPECTED_QUALIFIER_CONTROLS):
        for problem in Counted.problems:
            print('FAIL: ' + problem, file=sys.stderr)
        print('FAIL: paced_host_driver_contract rejected %d of %d drivers, %d of %d qualifiers' % (
            Counted.rejected, Counted.total, QualifierCounted.rejected, QualifierCounted.total), file=sys.stderr)
        return 1
    print('PASS: paced_host_driver_contract driver-controls=%d/%d qualifier-controls=%d/%d rejected' % (
        Counted.rejected, Counted.total, QualifierCounted.rejected, QualifierCounted.total))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
