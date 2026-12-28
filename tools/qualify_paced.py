#!/usr/bin/env python3
"""Exact-artifact qualification of the timer-paced guest: read-only over checks, evidence and native records.

It binds the Release and sanitizer canonical checks, their paced-guest evidence and the native background
run into one record, and claims only what passed. Every refusal prints "Refusal: CODE: detail" and exits 1.
"""
import argparse
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
TEXT_ROOT = ROOT


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    sys.modules[name] = value
    spec.loader.exec_module(value)
    return value


common = module('qualify_paced_artifact', ROOT / 'tools/compiled_artifact.py')
measure = module('qualify_paced_measure', ROOT / 'tools/measure.py')
verification = module('qualify_paced_verification', ROOT / 'tools/verification.py')
paced = module('qualify_paced_guest', ROOT / 'tools/paced_guest.py')
host = module('qualify_paced_host', ROOT / 'tools/check_paced_host.py')
compiled = module('qualify_paced_compiled', ROOT / 'tools/qualify_compiled.py')

CODES = ('tier_not_full', 'stale_check', 'configuration_mismatch', 'identity_mismatch', 'missing_evidence',
    'unavailable_counted', 'public_text')
PACED_CASES = ('installed', 'relocated', 'installed-wrong-pixel', 'installed-unsupported', 'installed-no-tick',
    'relocated-wrong-pixel', 'relocated-unsupported', 'relocated-no-tick')
CONTROL_EXIT = {'wrong-pixel': 77, 'unsupported': 75, 'no-tick': 74}
CONTROL_REASON = {'wrong-pixel': 'semantic_mismatch', 'unsupported': 'unsupported_instruction',
    'no-tick': paced.NO_TICK_PREFIX}
BLOCK_KEYS = {'manifest_sha256', 'image_sha256', 'observations', 'controls_sha256'}
CLAIMS = (
    'The original timer-paced C guest passes the installed and relocated SDK consumers in the Release and sanitizer '
    'configurations, with pixel-exact frames, drawing only inside the interrupt handler, wrap and reset replay.',
    'Six SDK controls fail with named reasons in both configurations: wrong pixel, unsupported instruction and no '
    'tick, for the installed and the relocated consumer.',
    'The AppKit executable, started directly from its bundle in the background, shows the guest: one completed tick per host update, tiles drawn through the '
    'production cached bitmap in the colour the observed input implies, responder-level press and release, and a '
    'reset that replays the initial trace, with no operating-system event queued.',
    'Three native controls fail with named reasons: WRONG_EXPECTED_PIXEL, MISSING_OUTPUT and SUPPRESSED_INPUT.',
)
OWN_WINDOW_CLAIM = 'Operating-system key events delivered to the own window were observed in an owner-authorised bounded run.'
UNQUALIFIED = ('macOS LaunchServices delivery for the paced app bundle', 'Hardware timing and cycle accuracy',
    'Holly, ASIC and VBlank routing', 'KOS and runtime libraries',
    'Retail software', 'FPU', 'Physical output, audibility and window capture', 'SH7091 equivalence', 'Hosted CI')
OWN_WINDOW_UNQUALIFIED = 'Own-window operating-system key events (unavailable unless the owner authorises a bounded foreground run)'


class Refusal(ValueError):
    def __init__(self, code, detail):
        super().__init__(code + ': ' + detail)
        self.code = code
        self.detail = detail


def require(condition, code, detail):
    if not condition:
        raise Refusal(code, detail)


def read_json(path, maximum=1024 * 1024):
    try:
        return host.read_json(path, maximum)
    except (OSError, ValueError, common.Refusal) as error:
        raise Refusal('missing_evidence', 'unreadable or malformed ' + Path(path).name + ': ' + str(error)) from error


def digest(path, maximum=256 * 1024 * 1024):
    try:
        return common.sha(path, maximum)
    except (OSError, common.Refusal) as error:
        raise Refusal('missing_evidence', 'unreadable ' + Path(path).name) from error


def validate_check(check, *, label, configuration, identity, required, artifacts):
    """One canonical check must be a fresh full-tier pass of this exact configuration, source and artifact set."""
    require(isinstance(check, dict) and type(check.get('schema')) is int and check['schema'] == 1, 'stale_check',
        label + ' check has an unknown schema')
    require(check.get('tier') == 'full', 'tier_not_full',
        label + ' check is tier ' + str(check.get('tier')) + '; only the full tier can qualify the paced guest')
    require(check.get('outcome') == 'passed', 'stale_check', label + ' check did not pass')
    require(check.get('configuration') == configuration, 'configuration_mismatch',
        label + ' check configuration is ' + str(check.get('configuration')) + ', expected ' + configuration)
    require(check.get('build_identity') == identity, 'identity_mismatch', label + ' check names another build identity')
    run_id = check.get('run_id')
    require(isinstance(run_id, str) and re.fullmatch('[0-9a-f]{32}', run_id) is not None, 'stale_check',
        label + ' check has no run id')
    executed = check.get('executed')
    require(isinstance(executed, list) and len(executed) == len(required) and sorted(executed) == sorted(required),
        'stale_check', label + ' check did not execute exactly the full inventory')
    require(check.get('artifacts') == artifacts, 'stale_check',
        label + ' check no longer matches the current artifacts and verification sources')


def validate_junit(path, required, label):
    try:
        verification.validate_junit(Path(path), required)
    except (OSError, ValueError, KeyError, TypeError, verification.ET.ParseError) as error:
        raise Refusal('missing_evidence', label + ' JUnit is missing, empty or has a skipped case: ' + str(error)) from error


def validate_block(check, admission, label):
    """The paced_guest block must name the current admission and the eight observed cases."""
    block = check.get('paced_guest')
    require(isinstance(block, dict) and set(block) == BLOCK_KEYS, 'missing_evidence',
        label + ' check carries no exact paced_guest block')
    require(block['observations'] == sorted(PACED_CASES), 'missing_evidence', label + ' paced case inventory differs')
    require(isinstance(block['controls_sha256'], str) and re.fullmatch('[0-9a-f]{64}', block['controls_sha256']) is not None,
        'missing_evidence', label + ' paced controls digest is malformed')
    require(block['manifest_sha256'] == admission['manifest_sha256'] and block['image_sha256'] == admission['image_sha256'],
        'stale_check', label + ' check binds another paced manifest or image than the current admission')
    return block


def validate_evidence_copy(evidence, block, *, identity, image_bytes, admission, label):
    """The per-configuration copy of the paced controls: its digest, identity, eight cases and their reasons."""
    path = Path(evidence) / 'paced-controls.json'
    require(path.is_file() and not path.is_symlink(), 'missing_evidence', label + ' paced evidence copy is missing')
    require(digest(path, 1024 * 1024) == block['controls_sha256'], 'missing_evidence',
        label + ' paced evidence copy differs from the digest in its check')
    record = read_json(path)
    cases = record.get('cases')
    require(record.get('status') == 'passed' and record.get('manifest_sha256') == admission['manifest_sha256']
        and record.get('image_sha256') == admission['image_sha256'], 'stale_check',
        label + ' paced evidence belongs to another admission')
    require(isinstance(cases, list) and all(isinstance(case, dict) for case in cases)
        and len(cases) == len(PACED_CASES) and {case.get('name') for case in cases} == set(PACED_CASES),
        'missing_evidence', label + ' paced evidence does not hold exactly the eight cases')
    for case in cases:
        if case['name'] in ('installed', 'relocated'):
            require(case.get('status') == 'passed', 'missing_evidence', label + ' paced positive was not passed')
            require(case.get('core_identity') == identity, 'identity_mismatch',
                label + ' paced positive ran against another Core configuration')
            try:
                paced.validate_report(subprocess.CompletedProcess([], case.get('exit_code'), case.get('stdout', ''), ''),
                    image_bytes, identity)
            except (common.Refusal, TypeError) as error:
                raise Refusal('missing_evidence', label + ' paced positive report is invalid: ' + str(error)) from error
        else:
            control = case['name'].split('-', 1)[1]
            require(case.get('status') == 'expected_failure' and case.get('exit_code') == CONTROL_EXIT[control]
                and isinstance(case.get('stderr'), str) and case['stderr'].startswith(CONTROL_REASON[control]),
                'missing_evidence', label + ' paced control ' + case['name'] + ' lacks its named reason')


def validate_pair(release, sanitizer):
    """Release and sanitizer must be two distinct builds of the same admitted paced guest."""
    require(release['build_identity'] != sanitizer['build_identity'], 'identity_mismatch',
        'Release and sanitizer checks name the same build identity; the configurations were conflated')
    for key in ('manifest_sha256', 'image_sha256', 'observations'):
        require(release['paced_guest'][key] == sanitizer['paced_guest'][key], 'configuration_mismatch',
            'the paced ' + key + ' differs between the Release and sanitizer checks')


def validate_native(kind, record, expect):
    """Re-check a native record through the driver and name the refusal by what is wrong."""
    errors = host.validate_record(record, expect=expect, kind=kind)
    if not errors:
        return
    text = '; '.join(errors)
    if re.search(r'another Core identity|another paced image', text):
        raise Refusal('identity_mismatch', text)
    if re.search(r'input changed|another canonical check', text):
        raise Refusal('stale_check', text)
    if re.search(r'unavailable|queued|own-window|non-key', text):
        raise Refusal('unavailable_counted', text)
    raise Refusal('missing_evidence', text)


def stale_native(text):
    return re.search(r'input changed|another Core identity|another paced image|another canonical check', text) is not None


def record_path(value):
    require(isinstance(value, str) and re.fullmatch(r'build-phase14/native/runs/[0-9a-f]{32}/record\.json', value) is not None,
        'missing_evidence', 'native latest pointer is malformed')
    path = ROOT / value
    require(path.is_file() and not path.is_symlink(), 'missing_evidence', 'native record is missing: ' + value)
    return path


def native_files(record, run_dir, release_archive):
    """The built and installed files a native record names must still be there, unchanged."""
    identity = record['identity']
    sdk = run_dir / 'sdk/lib/libdreamblast_core.a'
    config = run_dir / 'sdk/lib/cmake/Dreamblast/DreamblastConfig.cmake'
    require(digest(sdk) == identity['sdk_archive_sha256'] and digest(config) == identity['installed_package_sha256'],
        'missing_evidence', 'installed SDK of the native run changed')
    require(digest(release_archive) == identity['core_archive_sha256'], 'stale_check',
        'the Release Core archive changed after the native run')
    try:
        relation = compiled.archive_relation(common.bounded(release_archive, 16 * 1024 * 1024),
            common.bounded(sdk, 16 * 1024 * 1024))
    except ValueError as error:
        raise Refusal('identity_mismatch', 'installed archive is not the Release Core archive: ' + str(error)) from error
    for name, key in (('dreamblast-paced-host', 'host_executable_sha256'), ('dreamblast-paced-selftest', 'selftest_executable_sha256')):
        bundle = run_dir / 'host-build' / (name + '.app')
        require(digest(bundle / 'Contents/MacOS' / name) == identity[key]
            and digest(bundle / 'Contents/Resources/guest.bin', 65536) == identity['image_sha256'],
            'missing_evidence', 'native bundle ' + name + ' changed')
    return relation


def own_window(latest, expect):
    """passed only for an authorised run that delivered events and is current; everything else is unavailable."""
    pointer = latest.get('own_window')
    if pointer is None:
        return 'unavailable', 'no own-window run was authorised'
    record = read_json(record_path(pointer))
    errors = host.validate_record(record, expect=expect, kind='own-window')
    if errors:
        text = '; '.join(errors)
        if stale_native(text):
            return 'unavailable', 'a stale own-window record was ignored'
        raise Refusal('unavailable_counted', text)
    status = host.own_window_status(record)
    return status, ('an authorised bounded run passed' if status == 'passed' else 'the authorised run recorded its own-window preflight as unavailable')


def build_summary(label, build, configuration, required, admission):
    build = Path(build)
    require(build.is_dir() and not build.is_symlink(), 'missing_evidence', label + ' build directory is missing')
    identity = common.bounded(build / ('identity-' + configuration + '.txt'), 128).decode('ascii').strip()
    require(re.fullmatch(r'dreamblast-[0-9a-f]{64}', identity) is not None, 'identity_mismatch', label + ' identity is malformed')
    targets = read_json(build / ('targets-' + configuration + '.json'))
    check = read_json(build / 'evidence/check.json')
    sanitizers = targets.get('sanitizers')
    require((sanitizers == 'OFF') if configuration == 'Release' else (sanitizers == 'ON'), 'configuration_mismatch',
        label + ' build has sanitizers ' + str(sanitizers))
    artifacts = measure.artifact_hashes(targets) if check.get('tier') == 'full' else None
    validate_check(check, label=label, configuration=configuration, identity=identity, required=required,
        artifacts=artifacts)
    validate_junit(build / 'evidence/ctest.xml', required, label)
    block = validate_block(check, admission, label)
    validate_evidence_copy(build / 'evidence', block, identity=identity, image_bytes=admission['image_bytes'],
        admission=admission, label=label)
    return {'configuration': configuration, 'build_identity': identity, 'run_id': check['run_id'],
        'check_sha256': digest(build / 'evidence/check.json'), 'junit_sha256': digest(build / 'evidence/ctest.xml'),
        'archive': Path(targets['archive']), 'archive_sha256': digest(targets['archive']), 'paced_guest': block,
        'build_identity_file_sha256': digest(build / ('identity-' + configuration + '.txt'), 128),
        'total_seconds': check['total_seconds'], 'check': check}


def qualify(release_build, sanitizer_build, scratch, toolchain, timeout=60):
    try:
        verification.require_public_text(TEXT_ROOT)
    except ValueError as error:
        raise Refusal('public_text', str(error)) from error
    root = paced.workspace(scratch)
    tools = common.workspace(toolchain)
    policy = verification.validate_policy(json.loads((ROOT / 'tests/required-suites.json').read_text(encoding='utf-8')))
    required = policy['required']
    try:
        data = paced.admit(root, tools, timeout=timeout)
    except common.Refusal as error:
        raise Refusal('stale_check', 'the paced guest is not admitted: ' + str(error)) from error
    admission = {'manifest_sha256': common.sha(root / 'guest/manifest.json'), 'image_sha256': data['image']['sha256'],
        'image_bytes': data['image']['bytes']}
    release = build_summary('Release', release_build, 'Release', required, admission)
    sanitizer = build_summary('sanitizer', sanitizer_build, 'Debug', required, admission)
    validate_pair(release, sanitizer)
    try:
        expect = host.expectation(host.build_directory(release_build), root, tools, timeout)
    except host.DriverError as error:
        raise Refusal('stale_check', 'native expectation is unavailable: ' + str(error)) from error
    latest = read_json(root / 'native/latest.json')
    require(set(latest) <= {'schema', 'positive', 'controls', 'own_window'} and 'positive' in latest and 'controls' in latest,
        'missing_evidence', 'native latest pointers lack a positive or controls record')
    natives = {}
    for key, kind in (('positive', 'positive'), ('controls', 'controls')):
        path = record_path(latest[key])
        record = read_json(path)
        validate_native(kind, record, expect)
        relation = native_files(record, path.parent, release['archive'])
        natives[key] = {'run_id': record['run_id'], 'launch_method': record['launch_method'],
            'record': latest[key], 'record_sha256': digest(path),
            'archive_relationship': relation}
    status, note = own_window(latest, expect)
    claims = list(CLAIMS) + ([OWN_WINDOW_CLAIM] if status == 'passed' else [])
    unqualified = list(UNQUALIFIED) + ([] if status == 'passed' else [OWN_WINDOW_UNQUALIFIED])
    summary = lambda item: {key: item[key] for key in ('configuration', 'build_identity', 'run_id', 'check_sha256',
        'junit_sha256', 'archive_sha256', 'total_seconds')}
    return {'schema': 1, 'status': 'passed', 'tier': 'full', 'scope': 'local-paced-journey',
        'native_launch_method': host.LAUNCH_METHOD,
        'configurations': [summary(release), summary(sanitizer)],
        'paced_guest': {**admission, 'observations': sorted(PACED_CASES),
            'controls_sha256': {'Release': release['paced_guest']['controls_sha256'],
                'Debug': sanitizer['paced_guest']['controls_sha256']}},
        'native': natives, 'own_window': status, 'own_window_note': note,
        'claims': claims, 'unqualified': unqualified,
        'limits': ['Only macOS arm64 was exercised.',
            'The AppKit executable was started directly; LaunchServices delivery remains unqualified.',
            'Time is a synthetic retired-instruction model.',
            'Expectations are author-derived; no second independent author, hardware or third-party result exists.']}


def write_output(value, output, scratch):
    root = paced.workspace(scratch)
    destination = Path(output)
    destination = destination if destination.is_absolute() else ROOT / destination
    require(destination.parent == root and destination.name == 'qualification.json', 'missing_evidence',
        'qualification output must be build-phase14/qualification.json')
    common.write(destination, value)


def discard_stale(output):
    """A refusal must never leave an earlier passing record behind."""
    output = Path(output)
    if output.name == 'qualification.json' and output.parent.name == 'build-phase14' and not output.is_symlink():
        output.unlink(missing_ok=True)
        return True
    return False


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--release', required=True)
    parser.add_argument('--sanitizer', required=True)
    parser.add_argument('--scratch', default='build-phase14')
    parser.add_argument('--toolchain', default='build-phase9')
    parser.add_argument('--output', default='build-phase14/qualification.json')
    parser.add_argument('--timeout', type=int, default=60)
    options = parser.parse_args(argv)
    if not 1 <= options.timeout <= 60:
        parser.error('--timeout must be between 1 and 60 seconds')
    output = Path(options.output)
    output = output if output.is_absolute() else ROOT / output
    try:
        result = qualify(options.release, options.sanitizer, options.scratch, options.toolchain, options.timeout)
        write_output(result, options.output, options.scratch)
    except Refusal as error:
        discard_stale(output)
        print('Refusal: ' + error.code + ': ' + error.detail, file=sys.stderr)
        return 1
    except (OSError, ValueError, KeyError, TypeError, common.Refusal) as error:
        discard_stale(output)
        print('Refusal: missing_evidence: ' + str(error), file=sys.stderr)
        return 1
    except Exception:
        # An unforeseen failure still ends in a traceback, but never with an earlier passing record left behind.
        discard_stale(output)
        raise
    releases, sanitizers = result['configurations']
    print('PASS: paced qualification release=%s sanitizer=%s native=%s own-window=%s' % (
        releases['run_id'], sanitizers['run_id'], result['native']['positive']['run_id'], result['own_window']))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
