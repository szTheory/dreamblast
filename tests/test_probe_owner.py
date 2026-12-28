"""Owner-local real-BIOS probe lane: one schema:2 observation at true scope, never a CI pass.

Usage: python3 -I tests/test_probe_owner.py --driver PATH --bios PATH --flash PATH --disc PATH
       --expect-stage NAME [--record PATH | --write-record PATH] [--accept-blocker] [--budget N]

The driver runs with --repeat 2 and a declared stage budget. The runner asserts the report's
stage history contains the expected stage, the two repeats are identical, the handoff object
carries the addresses the expected stage implies, and the output carries no owner path, title,
serial or hash. With --record the observation is compared against the pre-registered owner record
through tools/frame_record.py, and a non-uniform frame is required. With --write-record the
observation's captured frame is written once as an owner record (pinned build identity) at the
caller's git-ignored path; the write is the pre-registration and an existing record is never
overwritten. With --accept-blocker a well-formed blocked outcome (a named stop at a known PC
below the expected stage) exits 0 and prints the blocker, without claiming the stage or the frame.

When a required input is absent the runner prints UNAVAILABLE and exits 77: an unavailable lane
is never a pass. Every input is owner-local and git-ignored; no path is printed and nothing is
written inside the tracked tree (only the caller's --write-record path is written). The
private-directory sentinel is composed from fragments so this tracked file carries no owner path
literal and still proves the observation carries none.
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))

STAGES = ('firmware-mapped', 'BIOS-entry', 'disc-read', 'IP.BIN', '1ST_READ', 'PVR-init',
          'license-screen', 'game-frame')
PROFILE = 'dreamcast-bios-disc-boot'
# Fragment-built so this tracked file never matches the tracked-tree path scan.
LOCAL_DOT = '.' + 'local/'
LOCAL_RETAIL = 'local/' + 'retail'
OWNER_HOME = '/' + 'Users' + '/'
SENTINEL = OWNER_HOME + 'owner' + '/' + LOCAL_RETAIL + '/' + 'index.tsv'
IDENTITY_KEYS = ('title', 'serial', 'disc_title', 'game_title', 'serial_number',
                 'disc_sha256', 'media_sha256', 'image_sha256')
BOOT_BUDGET = 2000000000
LATER_BUDGET = 500000000
RUN_TIMEOUT = 14400
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def unavailable(token):
    """One named reason and exit 77; no path and no pass."""
    print('UNAVAILABLE: ' + token)
    return 77


def stage_index(name):
    return STAGES.index(name) if name in STAGES else -1


def stage_arguments():
    """The full ladder budget: the boot chain gets 2B retired, every later stage 500M."""
    arguments = []
    for name in STAGES:
        value = BOOT_BUDGET if name == 'BIOS-entry' else LATER_BUDGET
        arguments += ['--stage-budget', '%s=%d' % (name, value)]
    return arguments


def launch(options):
    """One driver launch; exactly one JSON line, and no path is echoed by the driver."""
    arguments = [str(options.driver), '--bios', str(options.bios), '--flash', str(options.flash),
                 '--flash-source', 'owner', '--disc', str(options.disc), '--repeat', '2',
                 '--budget', str(options.budget)] + stage_arguments()
    try:
        done = subprocess.run(arguments, capture_output=True, text=True, timeout=RUN_TIMEOUT)
    except subprocess.TimeoutExpired:
        raise AssertionError('the owner lane did not finish within the declared bound')
    lines = done.stdout.splitlines()
    assert len(lines) == 1, 'the owner lane must print exactly one JSON line'
    return done.returncode, json.loads(lines[0]), done.stdout


def output_scope(text):
    """No owner path, title, serial or hash key may reach the observation."""
    assert SENTINEL not in text and LOCAL_DOT not in text and LOCAL_RETAIL not in text, text
    assert OWNER_HOME not in text, text
    for key in IDENTITY_KEYS:
        assert '"%s"' % key not in text, key


def blocked(report, expected, code):
    """A well-formed blocked outcome: a named stop at a known PC below the expected stage."""
    history = [item['stage'] for item in report.get('stage_history', [])]
    furthest = report.get('stage')
    assert furthest is None or furthest in STAGES, furthest
    assert report.get('stop_name'), report
    assert isinstance(report.get('pc'), int), report
    assert isinstance(report.get('retired'), int), report
    assert 'events' in report, report
    assert expected not in history, history
    assert code == 4, code
    print('BLOCKED: furthest=%s stop=%s pc=%d retired=%d' % (
        furthest if furthest is not None else 'none', report['stop_name'], report['pc'],
        report['retired']))
    return 0


def owner_record(report):
    """The owner record for a captured frame: pinned build identity and the record evidence fields."""
    import frame_record  # noqa: E402 - the record schema lives in the comparator
    assert report.get('status') == 'frame', report
    frame = report.get('frame')
    assert isinstance(frame, dict), report
    assert frame.get('non_uniform') is True, frame
    build = report.get('build_identity')
    assert isinstance(build, str) and build, report
    record = {'schema': 1, 'version': 1, 'kind': 'owner', 'profile': PROFILE,
              'build_identity': build, 'build_identity_source': 'pinned'}
    for key in frame_record.EVIDENCE_FIELDS:
        record[key] = report['retired'] if key == 'retired' else frame[key]
    frame_record.validate_record(record)
    return record


def write_owner_record(options, report):
    """Write the pre-registration once; an existing record is never rewritten."""
    target = Path(options.write_record)
    assert not target.exists(), 'the owner record already exists; it is written once'
    record = owner_record(report)
    with open(target, 'w', encoding='utf-8') as stream:
        json.dump(record, stream, indent=2, sort_keys=True)
        stream.write('\n')
    control('owner-record: the pre-registered owner record was written once')
    return 0


def owner_lane(options):
    expected = options.expect_stage
    index = stage_index(expected)
    assert index >= 0, 'unknown stage: ' + expected
    code, report, text = launch(options)
    assert report.get('schema') == 2 and report.get('profile') == PROFILE, report
    control('observation: one schema:2 line on the boot profile')
    assert report.get('status') != 'refused', report
    history = [item['stage'] for item in report.get('stage_history', [])]
    assert report.get('determinism') == {'repeats': 2, 'identical': True}, report
    control('determinism: two owner repeats were identical')
    if expected not in history:
        assert options.accept_blocker, 'the lane did not reach ' + expected + ': ' + str(history)
        output_scope(text)
        control('blocked-output-scope: no path, title, serial or hash key in the observation')
        return blocked(report, expected, code)
    control('stage: the report history contains ' + expected)
    handoff = report.get('handoff')
    assert isinstance(handoff, dict), report
    if index >= stage_index('IP.BIN'):
        assert isinstance(handoff.get('ipbin_pc'), int), handoff
        control('handoff-ipbin: the IP.BIN address was recorded')
    if index >= stage_index('1ST_READ'):
        assert isinstance(handoff.get('first_read_pc'), int), handoff
        control('handoff-first-read: the 1ST_READ address was recorded')
    if index >= stage_index('license-screen'):
        frame = report.get('frame')
        assert isinstance(frame, dict), report
        assert frame.get('non_uniform') is True, frame
        assert report.get('status') == 'frame', report
        control('frame: a captured non-uniform frame at the license screen')
    if options.record is not None:
        import frame_record  # noqa: E402 - the comparator is only needed with a record
        record = frame_record.load_record(options.record)
        outcome = frame_record.compare(record, report)
        assert outcome['record_match'] is True, outcome
        control('record: the observation matches the pre-registered owner record')
    output_scope(text)
    control('output-scope: no path, title, serial or hash key in the observation')
    if options.write_record is not None:
        return write_owner_record(options, report)
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--bios', required=True)
    parser.add_argument('--flash', required=True)
    parser.add_argument('--disc', required=True)
    parser.add_argument('--expect-stage', required=True)
    parser.add_argument('--record')
    parser.add_argument('--write-record')
    parser.add_argument('--accept-blocker', action='store_true')
    parser.add_argument('--budget', type=int, default=1000000)
    options = parser.parse_args()
    if options.record is not None and options.write_record is not None:
        parser.error('--record and --write-record are mutually exclusive')
    if not Path(options.driver).is_file():
        return unavailable('driver')
    for name in ('bios', 'flash', 'disc'):
        if not Path(getattr(options, name)).is_file():
            return unavailable(name)
    if options.record is not None and not Path(options.record).is_file():
        return unavailable('record')
    if options.expect_stage not in STAGES:
        return unavailable('stage')
    code = owner_lane(options)
    if code != 0:
        return code
    print('PASS: probe_owner controls=%d' % controls)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
