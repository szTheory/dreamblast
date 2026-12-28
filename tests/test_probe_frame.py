"""Generated frame lane: a generated disc's own IP.BIN code draws a 640x480 32-bit frame and the probe
captures it.

Usage: python3 -I tests/test_probe_frame.py <driver> <ON|OFF> [--group positive]

ON builds the generated frame BIOS and the generated frame disc in a temporary directory, runs the
driver with --repeat 2 and a stage budget that lets the draw finish, and asserts one schema:2
observation at status frame and stage license-screen with both handoff addresses, the IP.BIN magic,
a non-uniform 640x480 32-bit frame whose native hash equals the frozen oracle, the BIOS identity and
media hash recomputed from the generators, the raw display words, the field statement and two
identical repeats. OFF proves the default build refuses the retail option. Every input is generated
at run time; no owner firmware or disc enters the lane. The owner path sentinel is fragment-built so
this tracked file carries no owner path literal.
"""
import json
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
import probe_classify  # noqa: E402
import verification  # noqa: E402

SEED = 2026
API_REVISION = verification.header_api_revision()
PROFILE = 'dreamcast-bios-disc-boot'
STAGE_BUDGET = '--stage-budget', 'BIOS-entry=8000000'
LOCAL_DOT = '.' + 'local/'
LOCAL_RETAIL = 'local/' + 'retail'
OWNER_HOME = '/' + 'Users' + '/'
SENTINEL = OWNER_HOME + 'owner' + '/' + LOCAL_RETAIL + '/' + 'index.tsv'
IDENTITY_KEYS = ('title', 'serial', 'disc_title', 'game_title', 'serial_number',
                 'disc_sha256', 'media_sha256', 'image_sha256')
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def launch(driver, *arguments):
    """One driver launch; exactly one JSON line is required and no path is echoed."""
    done = subprocess.run([str(driver), *arguments], capture_output=True, text=True, timeout=120)
    lines = done.stdout.splitlines()
    assert len(lines) == 1, done.stdout
    return done.returncode, json.loads(lines[0]), done.stdout


def media_hash(disc, lbas):
    """The read-content FNV-1a-64 over the user sectors the frame program reads, in read order."""
    value = frame_oracle.FNV_OFFSET
    for lba in lbas:
        value = frame_oracle.fnv1a64(disc.user_sector(lba), value)
    return value


def output_scope(text):
    assert SENTINEL not in text and LOCAL_DOT not in text and LOCAL_RETAIL not in text, text
    assert OWNER_HOME not in text, text
    for key in IDENTITY_KEYS:
        assert '"%s"' % key not in text, key


def positive_group(driver, directory):
    firmware = bios_image.build(SEED, program='frame')
    bios, flash = firmware.write(directory / 'frame')
    disc = disc_image.build(SEED, 'f')
    gdi = disc.write(directory / 'frame-disc')
    expected = frame_oracle.expected_hash()
    control('frame-firmware: the generated frame BIOS and disc are seed-derived and repeatable')

    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                '--flash-source', 'generated', '--disc', str(gdi),
                                '--repeat', '2', *STAGE_BUDGET)
    assert code == 4, code
    assert report['schema'] == 2 and report['api_revision'] == API_REVISION, report
    assert report['profile'] == PROFILE and report['status'] == 'frame', report
    assert report['stage'] == 'license-screen' and report['stage_index'] == 6, report
    stages = [item['stage'] for item in report['stage_history']]
    assert stages == ['firmware-mapped', 'BIOS-entry', 'disc-read', 'IP.BIN', '1ST_READ',
                      'PVR-init', 'license-screen'], stages
    assert report['stop_name'] == 'unsupported_opcode', report
    assert report['pc'] == 0x8C010000, report
    control('frame-observation: status frame at license-screen with the five-stage history')

    handoff = report['handoff']
    assert 0x8C008300 <= handoff['ipbin_pc'] <= 0x8C00B6FF, handoff
    assert handoff['first_read_pc'] == 0x8C010000, handoff
    assert handoff['ipbin_magic'] is True and handoff['ipbin_read'] is True, handoff
    assert handoff['bootstrap_read'] is False, handoff
    control('frame-handoff: the IP.BIN and 1ST_READ addresses and the IP.BIN magic are recorded')

    frame = report['frame']
    assert frame['width'] == 640 and frame['height'] == 480 and frame['bpp'] == 32, frame
    assert frame['stride'] == 2560 and frame['address'] == 0x00200000, frame
    assert frame['format'] == 'x8r8g8b8' and frame['non_uniform'] is True, frame
    assert frame['uniform_value'] is None, frame
    assert frame['native_hash'] == format(expected, '016x'), (frame['native_hash'], expected)
    control('frame-geometry: 640x480 32-bit with the frozen oracle hash')

    assert frame['bios_identity'] == format(frame_oracle.fnv1a64(firmware.bios), '016x'), frame
    expected_media = media_hash(disc, list(range(45000, 45007)) + [45200])
    assert frame['media_hash'] == format(expected_media, '016x'), frame
    assert frame['frame_index'] == 0 and frame['stop_reason'] == 'unsupported_opcode', frame
    control('frame-record: the BIOS identity and media hash match the generators')

    assert frame['fb_r_ctrl'] == 0x0D and frame['fb_r_cfg2'] == 0, frame
    assert frame['fb_r_sof1'] == 0x00200000 and frame['fb_r_sof2'] == 0, frame
    assert frame['fb_w_sof1'] == 0 and frame['fb_r_size'] == 0x00077E7F, frame
    assert frame['spg_control'] == 0 and frame['spg_load'] == 0, frame
    assert frame['fb_line_double'] is False, frame
    assert frame['field_count'] == 1 and frame['field_lines'] == 480, frame
    assert frame['field_basis'] == 'one-field', frame
    control('frame-display: the raw display words and the one-field statement')

    assert report['determinism'] == {'repeats': 2, 'identical': True}, report
    control('frame-determinism: two repeats produced the same native hash')

    # --trace-pc normalizes P1/P2 through the physical mask like the handoff predicate: the P1
    # alias 0x80000000 matches the reset PC 0xA0000000 on the first chunk boundary.
    code, traced, ttext = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                 '--flash-source', 'generated', '--disc', str(gdi),
                                 '--trace-pc', '0x80000000', '--trace-word', '0xA05F8044')
    assert code == 4, code
    assert traced['trace'] is not None, traced
    assert traced['trace']['pc'] == 0xA0000000, traced['trace']
    assert traced['trace']['word_address'] == 0xA05F8044, traced['trace']
    assert 'g1' not in traced['trace'], traced['trace']
    control('frame-trace-alias: the P1 alias of the reset PC matches --trace-pc')
    output_scope(ttext)

    base = ('--bios', str(bios), '--flash', str(flash), '--flash-source', 'generated',
            '--disc', str(gdi))
    code, reset, _ = launch(driver, *base, '--trace-g1', '--trace-pc', '0x80000000')
    assert code == 4 and reset['trace']['pc'] == 0xA0000000, reset
    assert reset['trace']['g1']['packet_size'] == 0, reset
    assert reset['trace']['word'] is None and reset['trace']['word_address'] is None, reset
    assert reset['trace']['word_reads'] == 0, reset
    control('frame-g1-reset: bare G1 attachment captures reset without a word read')

    code, combined, _ = launch(driver, *base, '--trace-g1', '--trace-pc', '0x80000000',
                               '--trace-word', '0x80000000')
    assert code == 4 and combined['trace']['g1'] == reset['trace']['g1'], combined
    assert combined['trace']['word_reads'] == 1 and combined['trace']['word'] is not None, combined
    control('frame-g1-word: combined attachments perform one requested word read')

    words = bios_image.FRAME_PROGRAM_WORDS
    poll = (0x60F0, 0xC880, 0x8BFC, 0x0009)
    positions = [i for i in range(len(words) - len(poll) + 1)
                 if tuple(words[i:i + len(poll)]) == poll]
    assert positions, positions
    poll_pc = 0xA0000000 + positions[0] * 2
    packet = list(b''.join(word.to_bytes(2, 'little') for word in
                           disc_image.g1_packet_words(0x30, 0x20, 45150, 7)))
    code, first, _ = launch(driver, *base, '--budget', '1', '--trace-g1',
                            '--trace-pc', hex(poll_pc))
    assert code == 4 and first['trace']['pc'] == poll_pc, first
    assert first['trace']['g1']['packet_size'] == 12, first
    assert first['trace']['g1']['packet'] == packet, first
    assert first['trace']['word_reads'] == 0, first
    code, ranged, _ = launch(driver, *base, '--budget', '1', '--trace-g1',
                             '--trace-range', hex(poll_pc), hex(poll_pc + 6))
    assert code == 4 and ranged['trace'] == first['trace'], ranged
    control('frame-g1-poll: PC and range selectors capture the generated packet')

    code, last, _ = launch(driver, *base, '--budget', '1', '--trace-g1',
                           '--trace-range', hex(poll_pc), hex(poll_pc + 6), '--trace-last', '1')
    assert code == 4 and last['trace']['retired'] > first['trace']['retired'], last
    assert poll_pc <= last['trace']['pc'] <= poll_pc + 6, last
    assert last['trace']['word_reads'] == 0, last
    control('frame-g1-last: last range hit follows the first hit')

    for arguments in (('--trace-g1',), ('--trace-pc', '0x80000000'),
                      ('--trace-g1', '--trace-pc', '0x80000000', '--trace-range',
                       '0x80000000', '0x80000002'),
                      ('--trace-g1', '--trace-g1', '--trace-pc', '0x80000000')):
        code, refused, _ = launch(driver, *base, *arguments)
        assert code == 3 and refused['status'] == 'refused', (arguments, refused)
    control('frame-g1-selectors: missing conflicting and duplicate selectors are refused')

    for arguments in (('--trace-events', '--trace-g1', '--trace-pc', '0x80000000',
                       '--trace-last', '1', '--budget', '2'),
                      ('--trace-events', '--trace-g1', '--trace-pc', '0x80000000',
                       '--trace-last', '1', '--budget', '1', '--repeat', '2'),
                      ('--trace-events', '--trace-g1', '--trace-pc', '0x80000000',
                       '--budget', '1'),
                      ('--trace-events', '--trace-word', '0x80000000', '--trace-pc',
                       '0x80000000', '--trace-last', '1', '--budget', '1')):
        code, refused, _ = launch(driver, *base, *arguments)
        assert code == 3 and refused['status'] == 'refused', (arguments, refused)
    control('frame-g1-event-bounds: event tracing rejects unbounded or incompatible options')

    code, events, _ = launch(driver, *base, '--trace-events', '--trace-g1', '--trace-pc',
                             '0x80000000', '--trace-last', '1', '--budget', '1')
    assert code == 4 and events['trace']['word_reads'] == 0, events
    sequence = events['g1_events']
    assert sequence and all(set(event) == {'pc', 'retired', 'address', 'write', 'size',
                                           'phase', 'status', 'packet', 'value'}
                            for event in sequence), sequence
    assert all(sequence[i]['retired'] <= sequence[i + 1]['retired']
               for i in range(len(sequence) - 1)), sequence
    packet_events = [event for event in sequence if event['address'] == 0x005F7080
                     and event['write'] == 1]
    assert [event['size'] for event in packet_events[:6]] == [2, 4, 6, 8, 10, 12], packet_events
    assert [event['value'] for event in packet_events[:6]] == disc_image.g1_packet_words(
        0x30, 0x20, 45150, 7), packet_events
    assert packet_events[5]['packet'] == packet, packet_events[5]
    assert any(event['address'] == 0x005F709C and event['write'] == 0
               for event in sequence[sequence.index(packet_events[5]) + 1:]), sequence
    assert all(event['pc'] % 2 == 0 for event in sequence), sequence
    quiet = directory / 'quiet.bin'
    # A generated branch-to-self with a NOP delay slot never accesses G1.
    quiet.write_bytes(bytes.fromhex('fe af 09 00') + firmware.bios[4:])
    code, bounded, _ = launch(driver, '--bios', str(quiet), '--flash', str(flash),
                              '--flash-source', 'generated', '--trace-events', '--trace-g1',
                              '--trace-pc', '0x80000000', '--trace-last', '1', '--budget', '1',
                              '--stage-budget', 'BIOS-entry=32')
    assert code == 4 and bounded['retired'] == 33 and bounded['g1_events'] == [], bounded
    control('frame-g1-events: ordered generated packet writes precede the status read')

    output_scope(text)
    control('frame-output-scope: no path, title, serial or hash key in the observation')


def uniform_group(driver, directory):
    """Every uniform variant is a named frame-bar failure: non_uniform false with its value recorded."""
    firmware = bios_image.build(SEED, program='frame')
    bios, flash = firmware.write(directory / 'uniform')
    expected = {'black': 0x00000000, 'white': 0xFFFFFFFF, 'gray': 0x00C0C0C0,
                'display-only': 0x00000000, 'wrong-address': 0x00000000}
    hashes = {}
    texts = []
    for kind in ('black', 'white', 'gray', 'display-only', 'wrong-address'):
        disc = disc_image.build(SEED, 'f', frame=kind)
        gdi = disc.write(directory / ('uniform-' + kind))
        code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                    '--flash-source', 'generated', '--disc', str(gdi),
                                    '--repeat', '2', *STAGE_BUDGET)
        texts.append(text)
        assert code == 4, (kind, code)
        assert report['status'] == 'frame', (kind, report)
        assert report['stage'] != 'license-screen', (kind, report)
        frame = report['frame']
        assert frame['non_uniform'] is False, (kind, frame)
        assert frame['uniform_value'] == expected[kind], (kind, frame)
        assert report['determinism'] == {'repeats': 2, 'identical': True}, (kind, report)
        hashes[kind] = frame['native_hash']
        if kind == 'wrong-address':
            # The display decodes FB_R_SOF1, not the address the disc drew at.
            assert frame['address'] == 0x00400000, frame
        control('frame-uniform-%s: a %s frame reports uniform %#010x'
                % (kind, kind, expected[kind]))
    assert hashes['display-only'] == hashes['black'] == hashes['wrong-address'], hashes
    control('frame-display-only: the display registers without a draw report uniform black')
    control('frame-repeat-identity: every variant held its native hash across two repeats')
    for text in texts:
        output_scope(text)
    control('frame-uniform-scope: no path, title, serial or hash key in the uniform observations')


def build_gate(driver, directory):
    code, report, text = launch(driver, '--bios', str(directory / 'bios.bin'))
    assert code == 3, code
    assert report['schema'] == 1 and report['status'] == 'refused', report
    assert report['stage'] == 'arguments' and report['reason'] == 'arguments', report
    assert SENTINEL not in text, text
    control('build-gate: the default build refuses the retail option with the arguments reason')


def refused_record(label, token, action):
    """One record-mutation control: the action must fail with the named token."""
    try:
        action()
    except ValueError as error:
        assert token in str(error), (label, token, str(error))
        control('%s: refused (%s)' % (label, token))
        return
    raise AssertionError('control accepted: ' + label)


def record_group(driver, directory):
    """The lane observation satisfies the pre-registered record; every mutation fails by name."""
    firmware = bios_image.build(SEED, program='frame')
    bios, flash = firmware.write(directory / 'record')
    disc = disc_image.build(SEED, 'f')
    gdi = disc.write(directory / 'record-disc')
    record_path = root / 'docs' / 'frame-record.json'
    record = frame_record.load_record(record_path)

    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                '--flash-source', 'generated', '--disc', str(gdi),
                                '--repeat', '2', *STAGE_BUDGET)
    assert code == 4, code
    outcome = frame_record.compare(record, report)
    assert outcome['record_match'] is True and outcome['mismatch_field'] is None, outcome
    control('frame-record-match: the lane observation matches the tracked record')
    assert outcome['build_identity'] == report['build_identity'], outcome
    control('frame-record-build-runtime: the lane reports the run-time build identity as provenance')

    for field, token in (('native_hash', 'native_hash'), ('media_hash', 'media_hash'),
                         ('frame_index', 'frame_index'), ('stop_reason', 'stop_reason')):
        candidate = dict(record)
        candidate[field] = 1 if field == 'frame_index' else (
            'budget' if field == 'stop_reason' else '0' * 16)
        outcome = frame_record.compare(candidate, report)
        assert outcome['record_match'] is False and outcome['mismatch_field'] == token, (
            field, outcome)
        control('frame-record-mutation-%s: refused (%s)' % (field.replace('_', '-'), token))

    with tempfile.TemporaryDirectory(prefix='dreamblast-frame-record-') as temporary:
        scratch = Path(temporary)
        duplicate = scratch / 'duplicate.json'
        duplicate.write_text('{"schema": 1, "schema": 1}', encoding='utf-8')
        refused_record('frame-record-mutation-duplicate-key', 'duplicate JSON key',
                       lambda: frame_record.load_record(duplicate))
        oversized = scratch / 'oversized.json'
        oversized.write_bytes(b'{"schema": 1, "pad": "' + b'x' * (64 * 1024) + b'"}')
        refused_record('frame-record-mutation-oversized', 'byte bound',
                       lambda: frame_record.load_record(oversized))

    output_scope(text)
    record_text = record_path.read_text(encoding='utf-8')
    assert SENTINEL not in text and SENTINEL not in record_text
    control('frame-record-scope: no owner path in the observation or record')


def classifier_group(driver, directory):
    """A uniform frame is code 26 and a record mismatch is code 27, before the frame success."""
    registry = probe_classify.load_registry(root / 'docs' / 'probe-reasons.json')
    firmware = bios_image.build(SEED, program='frame')
    bios, flash = firmware.write(directory / 'classifier')
    record = frame_record.load_record(root / 'docs' / 'frame-record.json')

    disc = disc_image.build(SEED, 'f')
    gdi = disc.write(directory / 'classifier-positive')
    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                '--flash-source', 'generated', '--disc', str(gdi),
                                '--repeat', '2', *STAGE_BUDGET)
    assert code == 4, code
    positive_report = report
    verdict = probe_classify.classify(report, registry)
    assert verdict['name'] == 'frame' and verdict['code'] == 20, verdict
    control('frame-classifier-record-match: a matching non-uniform frame is code 20 frame')

    expected = {'black': 0x00000000, 'white': 0xFFFFFFFF, 'gray': 0x00C0C0C0}
    for kind, value in expected.items():
        variant = disc_image.build(SEED, 'f', frame=kind)
        gdi = variant.write(directory / ('classifier-' + kind))
        code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                    '--flash-source', 'generated', '--disc', str(gdi),
                                    '--repeat', '2', *STAGE_BUDGET)
        assert code == 4, (kind, code)
        verdict = probe_classify.classify(report, registry)
        assert verdict['name'] == 'uniform_frame' and verdict['code'] == 26, (kind, verdict)
        assert verdict['detail']['uniform_value'] == value, (kind, verdict)
        control('frame-classifier-uniform-%s: code 26 uniform %#010x' % (kind, value))

    mutated = dict(record)
    mutated['native_hash'] = '0' * 16
    outcome = frame_record.compare(mutated, positive_report)
    assert outcome['record_match'] is False and outcome['mismatch_field'] == 'native_hash', outcome
    annotated = frame_record.annotate(mutated, positive_report)
    assert annotated['frame']['record_match'] is False, annotated['frame']
    assert annotated['frame']['mismatch_field'] == 'native_hash', annotated['frame']
    verdict = probe_classify.classify(annotated, registry)
    assert verdict['name'] == 'frame_record_mismatch' and verdict['code'] == 27, verdict
    assert verdict['detail']['mismatch_field'] == 'native_hash', verdict
    control('frame-classifier-record-mismatch: code 27 with the named field')
    # The raw driver report carries no comparison, so the runner merge is what makes code 27
    # reachable; the unmerged report must stay code 20 rather than pass as a mismatch.
    assert probe_classify.classify(positive_report, registry)['code'] == 20
    control('frame-classifier-record-merge: the runner merge turns a raw frame into code 27')
    output_scope(text)


def main():
    assert len(sys.argv) >= 3, 'usage: test_probe_frame.py <driver> <ON|OFF> [--group NAME]'
    driver = Path(sys.argv[1]).resolve()
    gate = sys.argv[2].strip().upper()
    assert gate in ('ON', 'OFF'), gate
    group = 'all'
    if len(sys.argv) > 3:
        assert len(sys.argv) == 5 and sys.argv[3] == '--group', 'usage: --group NAME'
        group = sys.argv[4]
    with tempfile.TemporaryDirectory(prefix='dreamblast-probe-frame-') as temporary:
        directory = Path(temporary)
        if gate == 'ON':
            if group in ('all', 'positive'):
                positive_group(driver, directory)
            if group in ('all', 'uniform'):
                uniform_group(driver, directory)
            if group in ('all', 'record'):
                record_group(driver, directory)
            if group in ('all', 'classifier'):
                classifier_group(driver, directory)
        else:
            build_gate(driver, directory)
    print('PASS: probe_frame controls=%d' % controls)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
