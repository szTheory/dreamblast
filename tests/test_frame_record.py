"""Frame record contract: strict schema, independent oracle, freeze order, privacy and mutation.

The tracked record at docs/frame-record.json is a pre-registration: its geometry, native hash and
display registers come from the frozen pattern spec, its BIOS identity and media hash from the
generated firmware and disc, and its retired count, stop reason and remaining raw words from the
deterministic lane observation. This suite holds the record to that contract without running the
emulator, proves the spec/oracle commit strictly precedes the frame guest, and refuses every mutated
record by its named field. Standard library only; nothing is written inside the repository.
"""
import copy
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))
import bios_image  # noqa: E402
import disc_image  # noqa: E402
import frame_oracle  # noqa: E402
import frame_record  # noqa: E402

RECORD = root / 'docs' / 'frame-record.json'
ORACLE = root / 'tools' / 'frame_oracle.py'
SPEC = root / 'tests' / 'fixtures' / 'frame' / 'pattern.json'
GUEST = root / 'tools' / 'frame_guest.py'
SEED = 2026
HEX64 = re.compile(r'(?<![0-9a-f])[0-9a-f]{64}(?![0-9a-f])')
LOCAL_DOT = '.' + 'local/'
LOCAL_RETAIL = 'local/' + 'retail'
OWNER_HOME = '/' + 'Users' + '/'
SENTINEL = OWNER_HOME + 'owner' + '/' + LOCAL_RETAIL + '/' + 'index.tsv'
IDENTITY_KEYS = ('ti' + 'tle', 'ser' + 'ial', 'disc_' + 'title', 'game_' + 'title',
                 'serial_' + 'number', 'disc_' + 'sha256', 'media_' + 'sha256',
                 'image_' + 'sha256')
# The deterministic generated-lane observation (seed 2026, program frame, disc variant f). The
# record is pre-registered against these values; the live lane is compared to the record by
# tests/test_probe_frame.py, so a drift in either side fails by name.
LANE_OBSERVATION = {
    'retired': 2495408,
    'stop_reason': 'unsupported_opcode',
    'fb_r_ctrl': 0x0D,
    'fb_r_cfg2': 0,
    'fb_r_sof1': 0x00200000,
    'fb_r_sof2': 0,
    'fb_w_sof1': 0,
    'fb_r_size': 0x00077E7F,
    'spg_control': 0,
    'spg_load': 0,
    'fb_line_double': False,
    'field_count': 1,
    'field_lines': 480,
    'field_basis': 'one-field',
}
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def privacy_errors(text):
    """Every owner path, title, serial or full-media hash in one file's text."""
    errors = []
    if HEX64.search(text) is not None:
        errors.append('a 64-hex literal')
    for token in (LOCAL_DOT, LOCAL_RETAIL, OWNER_HOME):
        if token in text:
            errors.append('the owner path token ' + token)
    for key in IDENTITY_KEYS:
        if '"%s"' % key in text:
            errors.append('the owner identity key ' + key)
    return errors


def first_commit(path, runner=subprocess.run):
    """The commit that added a path; refuses when git ancestry is unavailable."""
    result = runner(['git', 'log', '--diff-filter=A', '--format=%H', '--', path],
                    cwd=root, capture_output=True, text=True, check=False)
    if result.returncode != 0:
        raise AssertionError('ancestry-unavailable: git log failed for ' + path)
    commits = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    if not commits:
        raise AssertionError('ancestry-unavailable: no adding commit for ' + path)
    return commits[-1]


def is_ancestor(older, newer):
    result = subprocess.run(['git', 'merge-base', '--is-ancestor', older, newer],
                            cwd=root, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            check=False)
    return result.returncode == 0


def check_freeze_order(commits):
    """The spec/oracle commit strictly precedes the frame guest commit; equal or reversed fails."""
    spec_commit, guest_commit = commits
    if spec_commit == guest_commit:
        raise AssertionError('spec and guest were added in the same commit; freeze order is unproven')
    if not is_ancestor(spec_commit, guest_commit):
        raise AssertionError('spec commit does not precede the guest commit')


def refused(label, token, action):
    """One mutation control: the action must raise ValueError carrying the named token."""
    try:
        action()
    except ValueError as error:
        assert token in str(error), (label, token, str(error))
        control('%s: refused (%s)' % (label, token))
        return
    raise AssertionError('control accepted: ' + label)


def refused_both(label, token, *actions):
    """One control: every module's validator must refuse with the named token."""
    for action in actions:
        try:
            action()
        except ValueError as error:
            assert token in str(error), (label, token, str(error))
        else:
            raise AssertionError('control accepted: ' + label)
    control('%s: refused (%s)' % (label, token))


def flat_observation(record, build_identity):
    """A flat evidence observation from the record, with a chosen run-time build identity."""
    fields = {key: record[key] for key in frame_record.EVIDENCE_FIELDS}
    fields['build_identity'] = build_identity
    return fields


def comparator_controls(record):
    """The comparator: match, build provenance, owner pin and the three CLI outcomes."""
    run_build = 'dreamblast-' + 'a' * 64
    outcome = frame_record.compare(record, flat_observation(record, run_build))
    assert outcome['record_match'] is True and outcome['mismatch_field'] is None, outcome
    assert outcome['build_identity'] == run_build, outcome
    control('comparator-match: a generated record matches an identical observation')

    other_build = 'dreamblast-' + 'b' * 64
    outcome = frame_record.compare(record, flat_observation(record, other_build))
    assert outcome['record_match'] is True and outcome['build_identity'] == other_build, outcome
    control('comparator-build-runtime: a generated build-identity difference is reported, not a mismatch')

    owner = copy.deepcopy(record)
    owner['kind'] = 'owner'
    owner['build_identity_source'] = 'pinned'
    owner['build_identity'] = run_build
    assert frame_record.compare(owner, flat_observation(record, run_build))['record_match'] is True
    outcome = frame_record.compare(owner, flat_observation(record, other_build))
    assert outcome['record_match'] is False and outcome['mismatch_field'] == 'build_identity', outcome
    control('comparator-owner-build: a pinned build-identity difference is the mismatch field')

    refused('comparator-unknown-key', 'unknown',
            lambda: frame_record.validate_record(
                {**record, 'unexpected': 1}))
    control('comparator-strict: a record with an unknown key is refused')

    with tempfile.TemporaryDirectory(prefix='dreamblast-frame-compare-') as temporary:
        scratch = Path(temporary)
        record_path = scratch / 'record.json'
        record_path.write_text(json.dumps(record), encoding='utf-8')
        observation_path = scratch / 'observation.json'
        observation_path.write_text(json.dumps(flat_observation(record, run_build)),
                                    encoding='utf-8')
        command = [sys.executable, '-I', str(root / 'tools' / 'frame_record.py'), 'check',
                   '--record', str(record_path), '--observation', str(observation_path)]
        matched = subprocess.run(command, capture_output=True, text=True, timeout=30)
        assert matched.returncode == 0, matched.stdout + matched.stderr
        assert json.loads(matched.stdout)['record_match'] is True, matched.stdout
        assert str(scratch) not in matched.stdout, matched.stdout
        control('comparator-cli-match: the check CLI exits 0 and prints no path')

        mismatch = flat_observation(record, run_build)
        mismatch['native_hash'] = '0' * 16
        observation_path.write_text(json.dumps(mismatch), encoding='utf-8')
        changed = subprocess.run(command, capture_output=True, text=True, timeout=30)
        assert changed.returncode == 1, changed.stdout + changed.stderr
        assert json.loads(changed.stdout)['mismatch_field'] == 'native_hash', changed.stdout
        assert str(scratch) not in changed.stdout, changed.stdout
        control('comparator-cli-mismatch: the check CLI exits 1 with the named field')

        malformed_path = scratch / 'malformed.json'
        malformed_path.write_text('{}', encoding='utf-8')
        malformed_command = [sys.executable, '-I', str(root / 'tools' / 'frame_record.py'),
                             'check', '--record', str(malformed_path),
                             '--observation', str(observation_path)]
        malformed = subprocess.run(malformed_command, capture_output=True, text=True, timeout=30)
        assert malformed.returncode == 3, malformed.stdout + malformed.stderr
        assert json.loads(malformed.stdout) == {'malformed': True}, malformed.stdout
        assert str(scratch) not in malformed.stdout, malformed.stdout
        control('comparator-cli-malformed: the check CLI exits 3 on a malformed record')


def line_double_control(record, spec, firmware, disc):
    """A line-doubled owner record round-trips through the oracle in the decoder's vocabulary.

    The decoder names two distinct field addresses two-fields and an equal pair
    two-fields-interleaved. The oracle must spell it the same way, or an owner record for a
    line-doubled frame can never pass check_record. The doubled spec is built from the frozen one
    so only the line-double bit, the second field address and the doubled height differ."""
    doubled = copy.deepcopy(spec)
    doubled['geometry']['height'] = spec['geometry']['height'] * 2
    doubled['geometry']['bytes'] = spec['geometry']['bytes'] * 2
    doubled['display']['line_double'] = True
    doubled['display']['control'] = spec['display']['control'] | 2  # bit 1 is line-double
    doubled['display']['sof2'] = spec['display']['sof1'] + 0x10000  # a distinct second field
    frame = frame_oracle.buffer_from_spec(doubled)
    candidate = copy.deepcopy(record)
    candidate.update({
        'kind': 'owner',
        'build_identity_source': 'pinned',
        'build_identity': 'dreamblast-' + 'a' * 64,
        'height': doubled['geometry']['height'],
        'native_hash': format(frame_oracle.fnv1a64(frame), '016x'),
        'non_uniform': frame_oracle.non_uniform(frame),
        'uniform_value': None,
        'fb_r_ctrl': doubled['display']['control'],
        'fb_r_sof1': doubled['display']['sof1'],
        'fb_r_sof2': doubled['display']['sof2'],
        'fb_r_size': doubled['display']['size'],
        'fb_line_double': True,
        'field_count': 2,
        'field_lines': doubled['geometry']['height'] // 2,
        'field_basis': 'two-fields',
    })
    frame_oracle.check_record(candidate, doubled, firmware, disc)
    control('line-double-owner: a line-doubled owner record round-trips through the oracle')


def main():
    record = frame_oracle.load_record(RECORD)
    control('schema: the committed record parses and matches the exact key set and types')

    spec = frame_oracle.load()
    firmware = bios_image.build(SEED, program='frame')
    disc = disc_image.build(SEED, 'f')
    frame_oracle.check_record(record, spec, firmware, disc)
    control('native-hash: the record native hash equals the independent oracle')
    control('identities: the record BIOS identity and media hash equal the generators')
    for key, value in LANE_OBSERVATION.items():
        assert record[key] == value, (key, record[key], value)
    control('lane-observation: the raw display words and field statement equal the lane observation')
    line_double_control(record, spec, firmware, disc)

    assert record['build_identity'] == 'runtime' and record['build_identity_source'] == 'observation'
    control('build-provenance: the generated record declares runtime provenance')
    owner = copy.deepcopy(record)
    owner['kind'] = 'owner'
    owner['build_identity_source'] = 'pinned'
    owner['build_identity'] = 'dreamblast-' + 'a' * 64
    frame_oracle.validate_record(owner)
    control('owner-build-identity: an owner-shaped record pins a concrete build identity')
    bad_owner = copy.deepcopy(owner)
    bad_owner['build_identity'] = 'runtime'
    refused('owner-build-runtime', 'concrete build identity',
            lambda: frame_oracle.validate_record(bad_owner))
    observed_owner = copy.deepcopy(owner)
    observed_owner['build_identity_source'] = 'observation'
    observed_owner['build_identity'] = 'runtime'
    refused_both('owner-build-observed', 'must pin the build identity',
                 lambda: frame_record.validate_record(observed_owner),
                 lambda: frame_oracle.validate_record(observed_owner))
    other_profile = dict(record, profile='dreamcast-video')
    refused_both('record-profile', 'not the boot profile',
                 lambda: frame_record.validate_record(other_profile),
                 lambda: frame_oracle.validate_record(other_profile))

    spec_commit = first_commit('tests/fixtures/frame/pattern.json')
    guest_commit = first_commit('tools/frame_guest.py')
    check_freeze_order((spec_commit, guest_commit))
    control('freeze-order: the pattern spec commit strictly precedes the frame guest commit')

    def missing_runner(*args, **kwargs):
        return subprocess.CompletedProcess(args, 1, '', 'git unavailable')
    try:
        first_commit('tools/frame_guest.py', runner=missing_runner)
    except AssertionError as error:
        assert 'ancestry-unavailable' in str(error), error
        control('ancestry: a missing git history is refused, never skipped')
    else:
        raise AssertionError('freeze-order check accepted missing ancestry')
    try:
        check_freeze_order((spec_commit, spec_commit))
    except AssertionError as error:
        assert 'same commit' in str(error), error
        control('freeze-order-same-commit: a shared adding commit is refused')
    else:
        raise AssertionError('freeze-order check accepted a shared commit')
    try:
        check_freeze_order((guest_commit, spec_commit))
    except AssertionError as error:
        assert 'does not precede' in str(error), error
        control('freeze-order-reversed: a reversed ancestry is refused')
    else:
        raise AssertionError('freeze-order check accepted reversed ancestry')

    for path in (RECORD, ORACLE, root / 'tests' / 'test_frame_record.py'):
        errors = privacy_errors(path.read_text(encoding='utf-8'))
        assert errors == [], (path.name, errors)
    control('privacy: the record, oracle and test carry no owner path, title, serial or hash')
    assert SENTINEL not in RECORD.read_text(encoding='utf-8')
    control('privacy-sentinel: the tracked record carries no owner path')

    def mutated(mutate):
        candidate = copy.deepcopy(record)
        mutate(candidate)
        return candidate

    refused('mutation-native-hash', 'native_hash',
            lambda: frame_oracle.check_record(
                mutated(lambda r: r.__setitem__('native_hash', '0' * 16)), spec, firmware, disc))
    refused('mutation-media-hash', 'media_hash',
            lambda: frame_oracle.check_record(
                mutated(lambda r: r.__setitem__('media_hash', '0' * 16)), spec, firmware, disc))
    refused('mutation-frame-index', 'frame_index',
            lambda: frame_oracle.check_record(
                mutated(lambda r: r.__setitem__('frame_index', 1)), spec, firmware, disc))
    refused('mutation-stop-reason', 'stop_reason',
            lambda: frame_oracle.check_record(
                mutated(lambda r: r.__setitem__('stop_reason', 'budget')), spec, firmware, disc))
    refused('mutation-raw-word', 'fb_r_ctrl',
            lambda: frame_oracle.check_record(
                mutated(lambda r: r.__setitem__('fb_r_ctrl', 0)), spec, firmware, disc))
    refused('mutation-field-statement', 'field_basis',
            lambda: frame_oracle.check_record(
                mutated(lambda r: r.__setitem__('field_basis', 'two-field')), spec, firmware, disc))
    refused('mutation-missing-schema', 'schema',
            lambda: frame_oracle.validate_record(mutated(lambda r: r.pop('schema'))))
    refused('mutation-unknown-key', 'unknown',
            lambda: frame_oracle.validate_record(mutated(lambda r: r.__setitem__('extra', 1))))

    with tempfile.TemporaryDirectory(prefix='dreamblast-frame-record-') as temporary:
        scratch = Path(temporary)
        duplicate = scratch / 'duplicate.json'
        duplicate.write_text('{"schema": 1, "schema": 1}', encoding='utf-8')
        refused('mutation-duplicate-key', 'duplicate JSON key',
                lambda: frame_oracle.load_record(duplicate))
        oversized = scratch / 'oversized.json'
        oversized.write_bytes(b'{"schema": 1, "pad": "' + b'x' * (64 * 1024) + b'"}')
        refused('mutation-oversized', 'byte bound',
                lambda: frame_oracle.load_record(oversized))
        nonfinite = scratch / 'nonfinite.json'
        nonfinite.write_text('{"schema": 1, "value": NaN}', encoding='utf-8')
        refused('mutation-non-finite', 'non-finite',
                lambda: frame_oracle.load_record(nonfinite))

    comparator_controls(record)

    print('PASS: frame_record controls=%d' % controls)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
