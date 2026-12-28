"""Tier contract (portable): the required suite inventory partitions into a portable and a full tier.

Counted controls prove each tier refusal against in-memory mutations or temporary directories, and real
configures prove the registered inventories equal the policy. Standard library only; nothing is written inside
the repository and no child process uses the network."""
import copy
import importlib.util
import json
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import tempfile
from unittest import mock

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
CHILD_TIMEOUT = 120
EXPECTED_CONTROLS = 46
FLAG = '-DDREAMBLAST_TIER=' + 'portable'
IDENTITY = 'tier-contract-identity'

verification = runpy.run_path(str(ROOT / 'tools/verification.py'))
check = runpy.run_path(str(ROOT / 'tools/check.py'))
spec = importlib.util.spec_from_file_location('dreamblast_tier_check_host', ROOT / 'tools/check_host.py')
check_host = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = check_host
spec.loader.exec_module(check_host)

policy = json.loads((ROOT / 'tests/required-suites.json').read_text(encoding='utf-8'))
verification['validate_policy'](policy)
controls = []


def refuse(label, fragment, call, *arguments):
    """The call must raise ValueError or AssertionError whose message carries the fragment."""
    try:
        call(*arguments)
    except (ValueError, AssertionError) as error:
        assert fragment in str(error), (label, fragment, str(error))
        print('CONTROL %s refused: %s' % (label, str(error)[:90]))
        return
    raise AssertionError('control accepted: ' + label)


def counted(name):
    controls.append(name)


def inventory(names):
    return {'tests': [{'name': name, 'properties': []} for name in names]}


def run(command):
    return subprocess.run(command, capture_output=True, text=True, timeout=CHILD_TIMEOUT, stdin=subprocess.DEVNULL)


def configure(build, *extra):
    return run(['cmake', '-S', str(ROOT), '-B', str(build), '-DBUILD_TESTING=ON', *extra])


def registered(build):
    result = run(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
    assert result.returncode == 0, result.stderr[-300:]
    names = [test['name'] for test in json.loads(result.stdout)['tests']]
    assert len(names) == len(set(names)), 'a suite is registered twice'
    return names


def cache_lines(build):
    return (Path(build) / 'CMakeCache.txt').read_text(encoding='utf-8').splitlines()


portable, local, required = policy['portable'], policy['local_toolchain'], policy['required']

# Positive shapes first, so every control below fails for its one named reason.
assert verification['select_tier'](policy, 'portable') == portable and verification['select_tier'](policy, 'full') == required
assert sorted(verification['validate_tier_inventory'](inventory(portable), policy, 'portable')) == sorted(portable)
assert sorted(verification['validate_tier_inventory'](inventory(required), policy, 'full')) == sorted(required)
GUEST = {'compiled_guest': {}, 'interactive_guest': {}, 'paced_guest': {}, 'float_guest': {}}


def extras(tier, wait=None):
    """A valid suite order, JUnit seconds and cost table for a tier: portable suites first, distinct seconds."""
    order = list(portable) + (list(local) if tier == 'full' else [])
    seconds = {name: 0.01 * (index + 1) for index, name in enumerate(order)}
    return {'suite_order': order, 'test_seconds': seconds, 'costs': verification['compute_costs'](seconds, policy, tier, wait)}


def stage_rows(tier):
    names = ['configure', 'build', 'inventory'] + (['tests'] if tier == 'portable' else ['tests-portable', 'tests-local']) + ['evidence']
    return [{'name': name, 'seconds': 0.5, 'exit_code': 0} for name in names]


def report_for(tier, **changes):
    base = {'tier': tier, 'executed': list(portable if tier == 'portable' else required), 'tests_timeout_seconds': 240,
            'stages': stage_rows(tier), **extras(tier)}
    if tier == 'full':
        base.update(GUEST)
    base.update(changes)
    return base


assert verification['validate_tier_evidence'](report_for('portable'), policy) == 'portable'
assert verification['validate_tier_evidence'](report_for('full'), policy) == 'full'

# 1. A portable inventory that lists a local suite is refused.
refuse('local-suite-in-portable', 'extra suites', verification['validate_tier_inventory'],
       inventory(portable + [local[0]]), policy, 'portable')
counted('local-suite-in-portable')

# 2. An inventory missing a portable suite is refused, for either tier.
refuse('missing-portable-suite', 'missing required tests', verification['validate_tier_inventory'],
       inventory(portable[1:]), policy, 'portable')
refuse('missing-suite-in-full', 'missing required tests', verification['validate_tier_inventory'],
       inventory(portable), policy, 'full')
counted('missing-portable-suite')

# 3. The tier recorded in a check report must match its executed list, in both directions.
refuse('portable-tier-full-list', 'executed suites differ from tier portable', verification['validate_tier_evidence'],
       {'tier': 'portable', 'executed': list(required)}, policy)
refuse('full-tier-portable-list', 'executed suites differ from tier full', verification['validate_tier_evidence'],
       {'tier': 'full', 'executed': list(portable), **GUEST}, policy)
refuse('portable-tier-guest-evidence', 'must not carry guest evidence', verification['validate_tier_evidence'],
       {'tier': 'portable', 'executed': list(portable), **GUEST}, policy)
refuse('tier-absent', 'lacks a known tier', verification['validate_tier_evidence'], {'executed': list(required)}, policy)
counted('tier-evidence-mismatch')

# 3b. A full check report must carry every kind of guest evidence: each key missing in turn, and none at all.
for key in GUEST:
    refuse('full-tier-without-' + key, 'lacks guest evidence: ' + key, verification['validate_tier_evidence'],
           {'tier': 'full', 'executed': list(required), **{name: value for name, value in GUEST.items() if name != key}}, policy)
refuse('full-tier-without-guest-evidence', 'lacks guest evidence', verification['validate_tier_evidence'],
       {'tier': 'full', 'executed': list(required)}, policy)
counted('full-tier-guest-evidence')

# 3b2. The float guest block is required in the full tier and refused in the portable tier, each on its own.
assert verification['GUEST_EVIDENCE_KEYS'] == ('compiled_guest', 'interactive_guest', 'paced_guest', 'float_guest')
refuse('full-tier-without-float-guest', 'lacks guest evidence: float_guest', verification['validate_tier_evidence'],
       {k: v for k, v in report_for('full').items() if k != 'float_guest'}, policy)
refuse('portable-tier-with-float-guest', 'must not carry guest evidence: float_guest', verification['validate_tier_evidence'],
       report_for('portable', float_guest={}), policy)
counted('float-guest-block-by-tier')

# 3c. The executed list must name exactly the tier's suites, not only have the right length.
same_length = (('one-name-swapped', list(required[:-1]) + ['not-a-suite']),
               ('one-name-repeated', list(required[:-1]) + [required[0]]))
assert all(len(changed) == len(required) for _, changed in same_length)
for label, changed in same_length + (('one-name-listed-twice', list(required) + [required[0]]),):
    refuse('executed-' + label, 'executed suites differ from tier full', verification['validate_tier_evidence'],
           {'tier': 'full', 'executed': changed, **GUEST}, policy)
counted('executed-set')

# 4. A suite listed in both tier arrays is refused.
both = copy.deepcopy(policy)
both['portable'].append(local[0])
refuse('suite-in-both-tiers', 'overlap', verification['validate_policy'], both)
counted('suite-in-both-tiers')

# 5. A required suite listed in neither tier array is refused.
neither = copy.deepcopy(policy)
neither['portable'].remove(portable[0])
refuse('suite-in-neither-tier', 'must partition required', verification['validate_policy'], neither)
counted('suite-in-neither-tier')

# 6. An unknown tier is refused by the selector, by the check driver and by a real configure.
refuse('unknown-tier-selector', 'unknown tier: bogus', verification['select_tier'], policy, 'bogus')
refuse('unknown-tier-driver', 'must be portable or full', check['tier_arguments'], ['-DDREAMBLAST_TIER=bogus'])
refuse('conflicting-tier-driver', 'conflicting', check['tier_arguments'], [FLAG, '-DDREAMBLAST_TIER=full'])
assert check['tier_arguments']([]) == ('full', ['-DDREAMBLAST_TIER=full'])
assert check['tier_arguments']([FLAG]) == ('portable', [FLAG])
assert check['tier_arguments'](['-D', 'DREAMBLAST_TIER=portable']) == ('portable', ['-D', 'DREAMBLAST_TIER=portable']), \
    'the split -D form must select the tier'
refuse('conflicting-split-tier-driver', 'conflicting', check['tier_arguments'], ['-D', 'DREAMBLAST_TIER=full', FLAG])
with tempfile.TemporaryDirectory(prefix='dreamblast-tier-bogus-') as bogus:
    result = configure(bogus, '-DDREAMBLAST_TIER=bogus')
    assert result.returncode != 0 and 'DREAMBLAST_TIER must be portable or full' in result.stdout + result.stderr, \
        'configure accepted an unknown tier'
    print('CONTROL unknown-tier-configure refused: DREAMBLAST_TIER must be portable or full')
counted('unknown-tier')

# Real configures: a portable configure registers exactly the portable array, then a stale-cache control, then full.
with tempfile.TemporaryDirectory(prefix='dreamblast-tier-cache-') as stale:
    result = configure(stale, FLAG)
    assert result.returncode == 0, result.stderr[-300:]
    portable_names = registered(stale)
    assert check['cached_tier'](cache_lines(stale)) == 'portable'
    assert sorted(portable_names) == sorted(portable), sorted(set(portable_names) ^ set(portable))
    assert not set(portable_names) & set(local), 'a local suite is registered in the portable tier'

    # 7. A stale portable cache cannot reach a plain check: the driver forces full and refuses a mismatching cache.
    with mock.patch.dict('os.environ', {'DREAMBLAST_BUILD_DIR': stale}), \
            mock.patch.object(subprocess, 'run', side_effect=lambda command, **kwargs: subprocess.CompletedProcess(command, 0, '', '')):
        assert check['main']([]) == 1
    failure = json.loads((Path(stale) / 'evidence/check.json').read_text(encoding='utf-8'))
    assert failure['outcome'] == 'failed' and failure['failure_stage'] == 'configure' and \
        'configured tier portable differs from requested tier full' in failure['error'], failure
    print('CONTROL stale-portable-cache refused: ' + failure['error'][:90])
    tier, arguments = check['tier_arguments']([])
    result = configure(stale, *arguments)
    assert tier == 'full' and result.returncode == 0, result.stderr[-300:]
    assert check['cached_tier'](cache_lines(stale)) == 'full', 'a forced configure kept the stale tier'
    full_names = registered(stale)
    assert sorted(full_names) == sorted(required), sorted(set(full_names) ^ set(required))
    counted('stale-portable-cache')

# 8. A portable check report is never accepted by the native canonical-check validator.
def native_validation(tier, executed, directory):
    # The validator resolves its inputs and report paths against its repository root, so the synthetic tree is a
    # temporary root holding copies of the repository files it reads (the verifier parses the header revision).
    top = Path(directory)
    for name in ('tests/required-suites.json', 'tools/verification.py', 'include/dreamblast/dreamblast.h'):
        (top / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, top / name)
    build = top / 'build'
    (build / 'evidence').mkdir(parents=True)
    archive = build / 'libsynthetic.a'
    archive.write_bytes(b'synthetic archive')
    digest = check_host.sha256(archive)
    report = {'schema': 1, 'outcome': 'passed', 'tier': tier, 'configuration': 'Release', 'run_id': 'a' * 32,
              'build_identity': IDENTITY, 'executed': list(executed), 'started_unix_ns': 1, 'started_monotonic_ns': 10,
              'finished_monotonic_ns': 20, 'ended_unix_ns': 2, 'total_seconds': 1.5, 'artifacts': {'archive': digest}}
    (build / 'evidence/check.json').write_text(json.dumps(report), encoding='utf-8')
    cases = ''.join('<testcase name="%s" status="run" time="0.01"/>' % name for name in executed)
    (build / 'evidence/ctest.xml').write_text('<testsuite tests="%d" failures="0" errors="0" skipped="0">%s</testsuite>' % (
        len(executed), cases), encoding='utf-8')
    real = runpy.run_path

    def stand_in(path, *arguments, **keywords):
        if str(path).endswith('tools/measure.py'):
            return {'artifact_hashes': lambda data: {'archive': digest}}
        return real(path, *arguments, **keywords)
    with mock.patch.object(check_host, 'ROOT', top), mock.patch.object(runpy, 'run_path', stand_in), \
            mock.patch.object(check_host, 'source_files_manifest', lambda: {}), \
            mock.patch.object(check_host, 'manifest_digest', lambda hashes: 'd' * 64):
        return check_host.validate_current_canonical_check(build, 'Release', IDENTITY, {}, archive)


with tempfile.TemporaryDirectory(prefix='dreamblast-tier-full-') as directory:
    accepted = native_validation('full', required, directory)
    assert accepted is not None and sorted(accepted['executed_suites']) == sorted(required), 'the synthetic full report is not accepted'
with tempfile.TemporaryDirectory(prefix='dreamblast-tier-native-') as directory:
    assert native_validation('portable', portable, directory) is None, 'a portable check report was accepted'
    print('CONTROL portable-report-native-validator refused: validate_current_canonical_check returned None')
counted('portable-report-native-validator')


# 9. The tier records of the recorded fixtures agree with the inventory; a record that moves a suite is refused.
def check_phase_tiers(tiers, name):
    assert set(tiers) == {'portable', 'local-toolchain'}, 'tier record keys: ' + name
    for suite in tiers['portable']:
        assert suite in portable, 'phase tier record disagrees with the inventory: %s lists %s as portable' % (name, suite)
    for suite in tiers['local-toolchain']:
        assert suite in local, 'phase tier record disagrees with the inventory: %s lists %s as local' % (name, suite)


records = {}
for name in ('system', 'timer'):
    fixture = json.loads((ROOT / ('tests/fixtures/sh4/%s.json' % name)).read_text(encoding='utf-8'))
    records[name] = fixture['tiers']
    check_phase_tiers(fixture['tiers'], name)
moved = copy.deepcopy(records['timer'])
moved['portable'].remove('timer_state')
moved['local-toolchain'].append('timer_state')
refuse('phase-tier-record-moved', 'phase tier record disagrees', check_phase_tiers, moved, 'timer')
counted('phase-tier-record')

# 10. The hosted fast job and the generated probe job each pass the portable flag exactly once; the native job never does.
workflow = (ROOT / '.github/workflows/check.yml').read_text(encoding='utf-8')


def check_workflow(text):
    fast, separator, native = text.partition('  native-host:')
    assert separator, 'workflow has no native-host job'
    placed = (text.count(FLAG), fast.count(FLAG), native.count(FLAG))
    assert placed == (2, 2, 0), 'portable flag placement: %s' % (placed,)
    assert re.search(r'(?m)^        run: cmake .* -DDREAMBLAST_TIER=portable ', fast), 'portable flag placement: not on the configure line'


check_workflow(workflow)
refuse('workflow-flag-absent', 'portable flag placement', check_workflow, workflow.replace(FLAG + ' ', '', 1))
refuse('workflow-flag-twice', 'portable flag placement', check_workflow,
       workflow.replace(FLAG, FLAG + ' ' + FLAG, 1))
refuse('workflow-flag-native', 'portable flag placement', check_workflow,
       workflow.replace(FLAG + ' ', '', 1).replace('python3 -I tools/check_host.py', 'python3 -I tools/check_host.py ' + FLAG, 1))
counted('workflow-flag-placement')


# The release cannot publish without the macOS and Windows jobs, and pull requests require one Linux aggregate.
release = (ROOT / '.github/workflows/release.yml').read_text(encoding='utf-8')
platforms = (ROOT / '.github/workflows/platforms.yml').read_text(encoding='utf-8')


def check_platform_gates(release_text, check_text, platform_text):
    assert 'uses: ./.github/workflows/platforms.yml' in release_text and re.search(r'(?m)^    needs: \[build, platforms, checks\]$', release_text), \
        'platform gate: release does not depend on the platform jobs'
    assert re.search(r'(?m)^  ci-required:\n(?:    .*\n)*?    needs: \[required-fast, retail-probe-generated\]$', check_text), 'platform gate: no Linux aggregate'
    assert re.search(r'(?m)^    needs: \[changed, macos, windows\]$', platform_text), 'platform gate: a platform job is not gated'
    assert '[ "$MACOS" = success ] && [ "$WINDOWS" = success ]' in platform_text, 'platform gate: a skipped platform job passes'
    assert '[ "$CHANGED" = success ]' in platform_text, 'platform gate: a failed change probe passes'
    assert 'continue-on-error' not in platform_text + release_text, 'platform gate: a failing job is tolerated'
    assert not re.search(r'(?m)^  (?:release|publish):\n(?:    .*\n|\n)*?    if:', release_text), 'platform gate: a release job is conditional'
    assert re.search(r'(?m)^  ci-required:\n(?:    .*\n)*?    if: \$\{\{ always\(\) \}\}$', check_text), 'platform gate: the aggregate can be skipped'


check_platform_gates(release, workflow, platforms)
for label, edit in (('release-ungated', (release.replace('needs: [build, platforms, checks]', 'needs: [build, platforms]'), workflow, platforms)),
                    ('release-ungated-older', (release.replace('needs: [build, platforms, checks]', 'needs: build'), workflow, platforms)),
                    ('no-aggregate', (release, workflow.replace('  ci-required:', '  other:'), platforms)),
                    ('windows-ungated', (release, workflow, platforms.replace('needs: [changed, macos, windows]', 'needs: [changed, macos]'))),
                    ('release-conditional', (release.replace('  publish:\n', '  publish:\n    if: always()\n'), workflow, platforms)),
                    ('tolerated-failure', (release, workflow, platforms.replace('  windows:\n', '  windows:\n    continue-on-error: true\n'))),
                    ('probe-ignored', (release, workflow, platforms.replace('[ "$CHANGED" = success ]', 'true'))),
                    ('aggregate-skippable', (release, workflow.replace('if: ${{ always() }}', 'if: ${{ false }}'), platforms)),
                    ('skip-passes', (release, workflow, platforms.replace('[ "$WINDOWS" = success ]', 'true')))):
    try:
        check_platform_gates(*edit)
    except AssertionError as error:
        assert 'platform gate' in str(error)
    else:
        raise AssertionError('planted platform gate failure passed: ' + label)
print('CONTROL platform-gates passed')

GUARD = "        if: github.event_name == 'push' && github.ref_type == 'tag'"


def check_release_wiring(release_text, check_text):
    # The release calls the check workflow (the sanitizer cell lives in it), can be rehearsed, and one step publishes.
    assert re.search(r'(?m)^  checks:\n(?:    .*\n)*?    uses: \./\.github/workflows/check\.yml$', release_text), \
        'platform gate: release has no checks job calling the check workflow'
    assert re.search(r'(?m)^  workflow_dispatch:$', release_text.split('jobs:')[0]), 'platform gate: release cannot be rehearsed'
    on_block = check_text.split('jobs:')[0]
    assert re.search(r'(?m)^  workflow_call:\n    inputs:\n      run_checks:\n(?:        .*\n)*?        default: true\n(?:        .*\n)*?        type: boolean\n', on_block), \
        'platform gate: check workflow is not callable with run_checks defaulting to true'
    group = re.search(r'(?m)^  group: (.*)$', check_text)
    assert group and 'github.workflow' not in group.group(1), 'platform gate: check concurrency derives from the caller workflow'
    steps = re.split(r'(?m)^      - ', release_text)
    publishing = [step for step in steps if 'gh release' in step]
    assert len(publishing) == 1 and GUARD in publishing[0].splitlines(), 'platform gate: gh release is not behind the push-and-tag guard'
    assert release_text.count('gh release') == publishing[0].count('gh release'), 'platform gate: gh release outside the guarded step'
    assert release_text.count('contents: write') == 1 and release_text.index('contents: write') > release_text.index('\n  publish:'), \
        'platform gate: write permission outside the publish job'


check_release_wiring(release, workflow)
for label, name, edit in (
        ('no-checks-job', 'release-sanitizer-gate', (release.replace('uses: ./.github/workflows/check.yml', 'uses: ./.github/workflows/platforms.yml'), workflow)),
        ('no-workflow-call', 'check-workflow-call', (release, workflow.replace('  workflow_call:', '  workflow_dispatch_again:', 1))),
        ('run-checks-defaults-false', 'check-workflow-call', (release, workflow.replace('default: true\n        type: boolean', 'default: false\n        type: boolean', 1) if 'default: true\n        type: boolean' in workflow else workflow.replace('required: false\n        default: true', 'required: false\n        default: false', 1))),
        ('concurrency-from-caller', 'check-concurrency-prefix', (release, workflow.replace('group: dreamblast-check-', 'group: ${{ github.workflow }}-', 1))),
        ('publish-unguarded', 'release-publish-guard', (release.replace(GUARD + '\n', '', 1), workflow)),
        ('guard-widened', 'release-publish-guard', (release.replace(GUARD, "        if: github.event_name != 'pull_request'", 1), workflow)),
        ('second-publisher', 'release-publish-guard', (release + '      - run: gh release delete x\n', workflow)),
        ('write-in-checks', 'release-publish-guard', (release.replace('  checks:\n    permissions:\n      contents: read', '  checks:\n    permissions:\n      contents: write', 1), workflow)),
        ('no-dispatch', 'release-dispatch-trigger', (release.replace('  workflow_dispatch:\n', '', 1), workflow))):
    refuse('release-wiring-' + label, 'platform gate', check_release_wiring, *edit)
    if name not in controls:
        counted(name)
print('CONTROL release-wiring passed')


# 11. Cheap first and the cost table. The order and the table are validated on every report, each refusal for its own reason.
def altered(tier, edit):
    report = copy.deepcopy(report_for(tier))
    edit(report)
    return report


def refuse_report(label, fragment, tier, edit):
    refuse(label, fragment, verification['validate_tier_evidence'], altered(tier, edit), policy)


refuse_report('cost-table-omits-a-suite', 'omits suite', 'full', lambda r: r['costs']['portable']['by_suite'].pop(portable[0]))
counted('cost-table-omits-a-suite')
refuse_report('cost-table-suite-under-wrong-tier', 'wrong tier', 'full',
              lambda r: r['costs']['portable']['by_suite'].update({local[0]: r['costs']['local_toolchain']['by_suite'][local[0]]}))
counted('cost-table-suite-under-wrong-tier')
refuse_report('cost-table-slowest-out-of-order', 'out of order', 'full',
              lambda r: r['costs']['slowest'].insert(0, r['costs']['slowest'].pop(1)))
counted('cost-table-slowest-out-of-order')
refuse_report('cost-table-negative-seconds', 'finite nonnegative', 'full',
              lambda r: r['costs']['portable']['by_suite'].update({portable[0]: -1.0}))
counted('cost-table-negative-seconds')
for label, bad in (('nan', float('nan')), ('infinity', float('inf'))):
    refuse_report('cost-table-' + label + '-seconds', 'finite nonnegative', 'portable',
                  lambda r, bad=bad: r['costs']['portable'].update({'seconds': bad}))
counted('cost-table-non-finite-seconds')
refuse_report('cost-table-differs-from-junit', 'differ from the JUnit times', 'portable',
              lambda r: r['test_seconds'].update({portable[0]: r['test_seconds'][portable[0]] + 1.0}))
counted('cost-table-differs-from-junit')
refuse_report('delivery-wait-negative', 'finite nonnegative', 'portable', lambda r: r['costs'].update({'delivery_wait_seconds': -2.0}))
counted('delivery-wait-negative')

# A wait nobody measured is absent, never defaulted; a supplied one is kept; a malformed environment value is refused.
assert 'delivery_wait_seconds' not in extras('portable')['costs'] and 'delivery_wait_seconds' not in extras('full')['costs']
assert verification['delivery_wait_from_environment']({}) is None
assert extras('portable', 2.5)['costs']['delivery_wait_seconds'] == 2.5
assert verification['validate_tier_evidence']({**report_for('portable'), **{'costs': extras('portable', 2.5)['costs']}}, policy) == 'portable'
print('CONTROL delivery-wait-absent-when-unmeasured passed')
counted('delivery-wait-absent-when-unmeasured')
for text in ('', '-1', 'nan', 'inf', '1e3', '1,5', ' 2'):
    refuse('delivery-wait-environment-' + (text or 'empty'), 'nonnegative decimal',
           verification['delivery_wait_from_environment'], {'DREAMBLAST_DELIVERY_WAIT_SECONDS': text})
assert verification['delivery_wait_from_environment']({'DREAMBLAST_DELIVERY_WAIT_SECONDS': '12.5'}) == 12.5
counted('delivery-wait-malformed-environment')

refuse_report('full-order-local-before-portable', 'started before portable suite', 'full',
              lambda r: r.update({'suite_order': local[:1] + list(portable) + local[1:]}))
counted('full-order-local-before-portable')
refuse_report('portable-order-lists-local-suite', 'outside the portable array', 'portable',
              lambda r: r.update({'suite_order': list(portable[:-1]) + [local[0]]}))
refuse_report('portable-costs-list-local-tier', 'unexpected entries', 'portable',
              lambda r: r['costs'].update({'local_toolchain': extras('full')['costs']['local_toolchain']}))
counted('portable-report-lists-local-suite')
refuse_report('full-report-without-order', 'suite order must be a list', 'full', lambda r: r.pop('suite_order'))
refuse_report('portable-report-without-costs', 'cost table: missing', 'portable', lambda r: r.pop('costs'))
counted('report-without-order-or-costs')

# 12. The test stages have one bounded, recorded wall bound: 240 s by default, whole seconds up to 900 by explicit variable.
KEY = 'DREAMBLAST_TESTS_TIMEOUT_SECONDS'
assert verification['tests_timeout_from_environment']({}) == 240
for text, value in (('240', 240), ('600', 600), ('900', 900)):
    assert verification['tests_timeout_from_environment']({KEY: text}) == value
for text in ('', '0', '179', '239', '901', '9999', '12345', '-180', '+600', ' 600', '600 ', '600.0', '6e2', '0x258', 'six hundred', '\u0666\u0660\u0660'):
    refuse('tests-timeout-environment-' + (text.strip() or 'empty'), 'must be whole seconds from 240 to 900',
           verification['tests_timeout_from_environment'], {KEY: text})
counted('tests-timeout-environment')
assert [verification['stage_timeout'](name, 600) for name in ('tests', 'tests-portable', 'tests-local')] == [600, 600, 600]
assert [verification['stage_timeout'](name, 600) for name in ('configure', 'build', 'inventory', 'evidence')] == [240, 240, 240, 240]
assert verification['stage_timeout']('tests') == 240
print('CONTROL tests-timeout-applies-to-the-test-stages-only passed')
counted('tests-timeout-stage-selection')
refuse_report('report-without-tests-timeout', 'tests timeout', 'portable', lambda r: r.pop('tests_timeout_seconds'))
for label, bad in (('below-default', 239), ('above-cap', 901), ('boolean', True), ('string', '600'), ('float', 600.0)):
    refuse_report('report-tests-timeout-' + label, 'tests timeout', 'full', lambda r, bad=bad: r.update({'tests_timeout_seconds': bad}))
assert verification['validate_tier_evidence'](altered('full', lambda r: r.update({'tests_timeout_seconds': 600})), policy) == 'full'
counted('report-tests-timeout')

# 13. The recorded stages carry the real order: the suite order is derived from the merged JUnit, so the stage list decides.
refuse_report('full-stages-local-before-portable', 'must record exactly tests-portable, tests-local', 'full',
              lambda r: r['stages'].insert(3, r['stages'].pop(4)))
refuse_report('full-stages-without-local', 'must record exactly tests-portable, tests-local', 'full',
              lambda r: r.update({'stages': [row for row in r['stages'] if row['name'] != 'tests-local']}))
refuse_report('portable-stages-with-a-split-run', 'must record exactly tests in that order', 'portable',
              lambda r: r.update({'stages': r['stages'] + [{'name': 'tests-local', 'seconds': 1.0, 'exit_code': 0}]}))
refuse_report('report-without-stages', 'stage list is missing', 'portable', lambda r: r.pop('stages'))
counted('test-stage-order')
for label, bad in (('nonzero', 1), ('none', None), ('boolean', False)):
    refuse_report('test-stage-exit-' + label, 'did not exit with code 0', 'full',
                  lambda r, bad=bad: r['stages'][4].update({'exit_code': bad}))
counted('test-stage-exit-code')
for label, edit in (('regex-metacharacter', lambda value: value['portable'].__setitem__(0, portable[0] + '|x')),
                    ('space', lambda value: value['portable'].__setitem__(0, portable[0] + ' x')),
                    ('empty', lambda value: value['portable'].__setitem__(0, ''))):
    changed = copy.deepcopy(policy)
    edit(changed)
    refuse('suite-name-' + label, '', verification['validate_policy'], changed)
counted('suite-name-grammar')

# 14. The three lane checkers derive the suite inventory from the policy: a lost suite is refused by name, a new
# suite and an API revision bump need no checker edit, and no checker carries a hand-written pin.
CHECKER_FILES = {'check_player': 'tools/check_player.py', 'check_libretro': 'tools/check_libretro.py',
                 'check_package': 'tools/check_package.py'}
checkers = {}
for checker_name, checker_path in CHECKER_FILES.items():
    checker_spec = importlib.util.spec_from_file_location('dreamblast_tier_' + checker_name, ROOT / checker_path)
    checker_module = importlib.util.module_from_spec(checker_spec)
    sys.modules[checker_spec.name] = checker_module
    checker_spec.loader.exec_module(checker_module)
    checkers[checker_name] = checker_module


def no_git(*arguments, **keywords):
    raise AssertionError('the invariants stage ran a child process')


def checker_invariants(checker_name, planted, revision=None):
    """Run one checker's invariants stage against a planted policy; return None when accepted, else the refusal."""
    module = checkers[checker_name]
    stub = mock.Mock(return_value=subprocess.CompletedProcess([], 0, '', ''))
    patches = [mock.patch.object(module.common, 'strict', return_value=planted),
               mock.patch.object(module, 'run_checked', stub if checker_name == 'check_player' else no_git)]
    if revision is not None:
        patches.append(mock.patch.object(module, 'API_REVISION', revision))
    for patch in patches:
        patch.start()
    try:
        if checker_name == 'check_player':
            module.invariants_stage(60, [], Path('build-contract-unused'))
            assert stub.call_count == 1 and stub.call_args[0][0] == 'invariants_canonical', stub.call_args_list
        else:
            module.invariants_stage(60, [])
        return None
    except module.DriverError as error:
        assert error.category == 'INVARIANTS', error.category
        return str(error)
    finally:
        for patch in reversed(patches):
            patch.stop()


def planted_lost(checker_name):
    lost = copy.deepcopy(policy)
    lost['portable'].remove(portable[0])
    refusal = checker_invariants(checker_name, lost)
    assert refusal is not None and 'must partition required' in refusal, (checker_name, refusal)
    print('CONTROL checker-lost-suite-%s refused (invariants stage): %s' % (checker_name, refusal[:80]))


def planted_new(checker_name):
    grown = copy.deepcopy(policy)
    grown['required'].append('planted_new_suite')
    grown['portable'].append('planted_new_suite')
    assert checker_invariants(checker_name, grown) is None, checker_name
    print('CONTROL checker-new-suite-%s accepted with no checker edit' % checker_name)


assert all(checker_invariants(name, policy) is None for name in checkers), 'a checker refused the real policy'

planted_lost('check_player')
counted('checker-lost-suite-check_player')

shrunken = copy.deepcopy(policy)
for key in ('required', 'portable'):
    shrunken[key].remove(portable[0])
verification['validate_policy'](shrunken)
refuse('registered-suite-missing-from-policy', 'extra suites', verification['validate_tier_inventory'],
       inventory(portable), shrunken, 'portable')
counted('registered-suite-missing-from-policy')

planted_new('check_player')
counted('checker-new-suite-check_player')

for checker_name in ('check_libretro', 'check_package'):
    planted_lost(checker_name)
    counted('checker-lost-suite-' + checker_name)
    planted_new(checker_name)
    counted('checker-new-suite-' + checker_name)

for checker_name, module in checkers.items():
    assert checker_invariants(checker_name, policy, module.API_REVISION + 1) is None, checker_name
print('CONTROL checker-api-revision-bump accepted by all three invariants stages')
counted('checker-api-revision-bump')

PIN_TOKENS = ('SUITE_TOTAL', 'SUITE_PORTABLE', 'SUITE_LOCAL', 'API_REVISION_EXPECTED', 'BASE_REF', 'diff_base',
              'DREAMBLAST_DIFF_BASE', 'invariants_boundary', 'invariants_worktree', '85 = 63', 'against --base',
              'against ``--base``')


def pin_tokens(text):
    code = '\n'.join(line for line in text.splitlines() if not line.lstrip().startswith('#'))
    return [token for token in PIN_TOKENS if token in code]


for checker_path in CHECKER_FILES.values():
    source = (ROOT / checker_path).read_text(encoding='utf-8')
    assert pin_tokens(source) == [], (checker_path, pin_tokens(source))
    for token in PIN_TOKENS:
        assert pin_tokens(source + '\nPLANTED = "%s"\n' % token) == [token], (checker_path, token)
print('CONTROL checker-pin-tokens refused each planted token by name in all three checkers')
counted('checker-pin-tokens')


# The hosted rehearsal result is checked offline; the run shapes below are canned, the real names are confirmed by the first dispatch.
rehearsal = runpy.run_path(str(ROOT / 'tools/ci/check_rehearsal.py'))


def canned_run(sanitizer='success', publish='success', step='skipped', publish_job=True):
    jobs = [{'name': 'checks / required-fast (clang-sanitizers, clang, Debug, ON, OFF)', 'conclusion': sanitizer, 'steps': []},
            {'name': 'checks / required-fast (gcc-release, gcc, Release, OFF, ON)', 'conclusion': 'success', 'steps': []},
            {'name': 'checks / ci-required', 'conclusion': 'success', 'steps': []},
            {'name': 'build', 'conclusion': 'success', 'steps': []},
            {'name': 'platforms / platform-gate', 'conclusion': 'success', 'steps': []}]
    if publish_job:
        jobs.append({'name': 'publish', 'conclusion': publish,
                     'steps': [{'name': 'Rehearsal publishes nothing', 'conclusion': 'success'},
                               {'name': 'Create or update the GitHub release', 'conclusion': step}]})
    return {'jobs': jobs}


def rehearsal_refusal(run, fragment, expect_publication=False):
    try:
        rehearsal['check'](run, expect_publication)
    except rehearsal['Refused'] as error:
        assert fragment in str(error), (fragment, str(error))
        print('CONTROL rehearsal-checker refused: %s' % str(error)[:90])
        return
    raise AssertionError('rehearsal checker accepted: ' + fragment)


rehearsal['check'](canned_run())
rehearsal['check'](canned_run(step='success'), True)
rehearsal_refusal(canned_run(sanitizer='skipped'), 'skipped')
rehearsal_refusal(canned_run(sanitizer='failure'), 'concluded failure')
rehearsal_refusal(canned_run(step='success'), 'must be skipped')
rehearsal_refusal(canned_run(publish_job=False), 'no job named publish')
rehearsal_refusal(canned_run(step='skipped'), 'must publish', True)
counted('rehearsal-checker')

assert len(controls) == EXPECTED_CONTROLS, controls
assert len(full_names) == len(portable_names) + len(local), (len(full_names), len(portable_names), len(local))
print('PASS: tier_contract portable=%d local_toolchain=%d controls=%d/%d rejected configure=portable:%d full:%d' % (
    len(portable), len(local), len(controls), EXPECTED_CONTROLS, len(portable_names), len(full_names)))
