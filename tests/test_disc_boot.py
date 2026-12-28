"""End-to-end matrix: generated discs boot to their own marker, and every listed fault gives a named refusal."""
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))
import disc_faults  # noqa: E402
import disc_image  # noqa: E402
import verification  # noqa: E402

API_REVISION = verification.header_api_revision()

command = Path(sys.argv[1]).resolve()
driver = Path(sys.argv[2]).resolve()
PROFILE = 'dreamcast-hle-disc-boot'
# missing_file removes the boot-file track from the directory, so the disc is refused when it is opened;
# boot_file_missing (a root directory without the named file) is covered by a renamed directory entry below.
REASONS = disc_faults.REASONS
# Reasons proven elsewhere. The two argument-level reasons are counted only when a launch of this suite
# reported them (unknown, repeated or malformed flags; an image without a base). The two unit-level reasons
# no file can reach (out_of_memory, load_refused) are proven by the UNIT lines of the disc_boot_state suite,
# each printed by the case that proves it.
ARGUMENT_LEVEL = {'arguments', 'base_lba_missing'}
UNIT_LEVEL = {'out_of_memory', 'load_refused'}
launches = 0
matrix_launches = 0
argument_seen = set()


def enumerators(header_text):
    block = re.search(r'typedef enum dbdisc_reason \{(.*?)\} dbdisc_reason;', header_text, re.S)
    assert block, 'no dbdisc_reason enum'
    return [name.lower() for name in re.findall(r'DBDISC_([A-Z0-9_]+)', block.group(1))]


def name_table(source_text):
    block = re.search(r'reason_names\[\] = \{(.*?)\};', source_text, re.S)
    assert block, 'no reason_names table'
    return re.findall(r'"([a-z0-9_]+)"', block.group(1))


def coverage_errors(header_text, source_text, matrix_reasons, argument_reasons):
    """Every difference between the enum, the name table and the cases that cover them; empty means covered."""
    enum, names = enumerators(header_text), name_table(source_text)
    errors = []
    if enum != names:
        errors.append('enum and names differ: no name for %s, no enumerator for %s'
                      % (sorted(set(enum) - set(names)), sorted(set(names) - set(enum))))
        if sorted(enum) == sorted(names):
            errors.append('same names in a different order')
    if len(set(names)) != len(names):
        errors.append('duplicate names')
    if not names or names[0] != 'none':
        errors.append('the first name is not none')
    wanted = set(enum) - {'none'}
    covered = set(matrix_reasons) | set(argument_reasons) | UNIT_LEVEL
    if wanted - covered:
        errors.append('no case for %s' % sorted(wanted - covered))
    if covered - wanted:
        errors.append('case for unknown reason %s' % sorted(covered - wanted))
    return errors


def matrix_problems(lines, cases):
    """Differences between the driver's lines and the case table (name, spec, stage, reason)."""
    found = []
    if len(lines) != len(cases):
        return ['line count %d for %d cases' % (len(lines), len(cases))]
    for index, (line, (name, _, stage, reason)) in enumerate(zip(lines, cases)):
        state = '-' if reason == 'ok' else 'intact'
        if line != 'C %d %s %s %s' % (index, stage, reason, state):
            found.append('%s: %s' % (name, line))
    return found


def precedence_problems(lines, pairs):
    """Differences between the driver's lines (a pair line, then its second-fault-alone line, per pair) and the table.

    Each pair row is (name, winner, loser, stage_both, stage_alone); a refusal must leave its state intact."""
    found = []
    if len(lines) != 2 * len(pairs):
        return ['line count %d for %d pairs' % (len(lines), len(pairs))]
    for number, (name, winner, loser, stage_both, stage_alone) in enumerate(pairs):
        for line, stage, reason, label in ((lines[2 * number], stage_both, winner, 'both faults'),
                                           (lines[2 * number + 1], stage_alone, loser, 'second fault alone')):
            parts = line.split()
            if len(parts) != 5 or parts[0] != 'C' or (parts[2], parts[3], parts[4]) != (stage, reason, 'intact'):
                found.append('%s (%s): %s' % (name, label, line))
    return found


def launch(*arguments, temporary):
    """One launch; every launch counts toward the sanitizer budget. Returns (exit code, report)."""
    global launches
    launches += 1
    done = subprocess.run([str(command), *arguments], capture_output=True, text=True, timeout=10)
    lines = done.stdout.splitlines()
    assert len(lines) == 1, done.stdout
    assert temporary not in done.stdout and str(command) not in done.stdout
    report = json.loads(lines[0])
    assert report['schema'] == 1 and report['api_revision'] == API_REVISION and report['profile'] == PROFILE, report
    if report['stage'] == 'arguments':
        assert report['reason'] in ('arguments', 'base_lba_missing'), report
        argument_seen.add(report['reason'])
    return done.returncode, report


def refusal(code, report, stage, reason):
    assert code == 3 and report['status'] == 'refused' and report['stage'] == stage, (code, report)
    assert report['reason'] == reason, report
    assert 'serial_hex' not in report, report


def trace_problems(report, expected):
    """Compare one returned run with the trace model."""
    trace, reads = expected
    problems = []
    if report.get('status') != 'returned' or report.get('stop') != 8:
        problems.append('return')
    if report.get('serial_hex') != trace.hex():
        try:
            actual = disc_image.parse_trace(bytes.fromhex(report.get('serial_hex', '')), disc_image.SCRIPT)
        except (TypeError, ValueError, disc_image.TraceError):
            problems.append('serial trace')
        else:
            wanted = disc_image.parse_trace(trace, disc_image.SCRIPT)
            for entry, got, want in zip(disc_image.SCRIPT, actual, wanted):
                if got == want:
                    continue
                if entry.get('toc'):
                    name = 'table of contents'
                elif entry['dump'][0] == disc_image.STATUS_BLOCK:
                    name = 'status block'
                else:
                    name = 'serial trace'
                if name not in problems:
                    problems.append(name)
    if report.get('read_count') != len(reads) or report.get('reads') != reads:
        problems.append('sector reads')
    return problems


def marker_run(disc, directory, temporary):
    code, report = launch('--disc', str(disc.write(directory)), temporary=temporary)
    script = disc_image.SCRIPT
    expected = disc_image.expected_trace(disc, script)
    assert code == 0 and not trace_problems(report, expected), (code, trace_problems(report, expected))
    parsed = disc_image.parse_trace(bytes.fromhex(report['serial_hex']), script)
    assert parsed[-1][2] == disc.user_sector(disc_image.MARKER_LBA)[:16]
    abi = disc_image.abi_constants()
    failures = {}
    seen_windows = {}
    compared_toc = False
    for entry, (_, result, window) in zip(script, parsed):
        if entry.get('toc'):
            assert window == disc_image.toc_bytes(disc, 1)
            compared_toc = True
        if entry.get('refused'):
            name = entry['refused']
            assert result == abi['CHECK_FAILED'] and window == abi[name].to_bytes(4, 'little') + bytes(12)
            failures[name] = failures.get(name, 0) + 1
        if entry.get('preserved'):
            assert window == seen_windows[entry['dump']]
        elif entry['dump'][1]:
            seen_windows[entry['dump']] = window
    assert compared_toc
    assert failures == {'ERROR_NO_RAW': 1, 'ERROR_RANGE': 1, 'ERROR_NOT_DATA': 1}
    assert [row for row in report['reads'] if row['status'] != 0] == [
        {'lba': disc_image.VOLUME_LBA, 'form': 1, 'status': 4}
    ]
    assert not {disc_image.MARKER_LBA - 1, 45040} & {row['lba'] for row in report['reads']}
    return report, expected, parsed[-1][2]


def g1_problems(report, expected):
    """Compare one returned run of variant d with the register model, naming each record that differs."""
    trace, reads = expected
    problems = []
    if report.get('status') != 'returned' or report.get('stop') != 8:
        problems.append('return')
    if report.get('serial_hex') != trace.hex():
        try:
            actual = disc_image.parse_g1_trace(bytes.fromhex(report.get('serial_hex', '')), disc_image.G1_SCRIPT)
        except (TypeError, ValueError, disc_image.TraceError) as error:
            problems.append('serial trace: %s' % (error.args[0] if isinstance(error, disc_image.TraceError) else 'hex'))
        else:
            wanted = disc_image.parse_g1_trace(trace, disc_image.G1_SCRIPT)
            problems.extend(got[0] for got, want in zip(actual, wanted) if got != want)
    if report.get('read_count') != len(reads) or report.get('reads') != reads:
        problems.append('sector reads')
    return problems


def g1_run(disc, directory, temporary):
    """Boot a variant d disc through the CLI; its serial bytes and read log must equal the register model."""
    code, report = launch('--disc', str(disc.write(directory)), temporary=temporary)
    expected = disc_image.g1_expected_trace(disc, disc_image.G1_SCRIPT)
    assert code == 0 and not g1_problems(report, expected), (code, g1_problems(report, expected))
    assert report['reads'] == [{'lba': disc_image.MARKER_LBA, 'form': 0, 'status': 0}], report['reads']
    return report, expected


def g1_controls(disc, report, expected, directory, temporary):
    """False-pass controls of the G1 journeys; each is refused with its own named reason."""
    trace, _ = expected
    script = disc_image.G1_SCRIPT

    def refused(data, reason):
        try:
            disc_image.parse_g1_trace(data, script)
        except disc_image.TraceError as error:
            assert error.args == (reason,), (reason, error.args)
        else:
            raise AssertionError('G1 trace parser accepted %s' % reason)

    # A guest that reaches its marker through the BIOS vector never touches the task file.
    syscall_trace, _ = disc_image.expected_trace(disc_image.build(disc.seed, 'c'), disc_image.SCRIPT)
    assert syscall_trace != trace
    refused(syscall_trace, 'tag_mismatch')
    assert g1_problems(dict(report, serial_hex=syscall_trace.hex()), expected) == ['serial trace: tag_mismatch']
    print('CONTROL gd-g1-syscall-guest: a trace from the BIOS-vector guest is refused as tag_mismatch')
    first = disc_image.G1_SCRIPT[[e['name'] for e in script].index('read_status')]
    flipped = bytearray(trace)
    flipped[1] ^= 0x08
    assert flipped[1] == 0x50 and first['tag'] == flipped[0]
    assert g1_problems(dict(report, serial_hex=flipped.hex()), expected) == ['read_status']
    print('CONTROL gd-g1-flipped-status: one changed status byte is a value mismatch naming read_status')
    cut, at = None, 0
    for entry in script:
        if entry['name'] == 'gap_status':
            cut = at
            break
        if entry['name']:
            at += 1 + disc_image.g1_payload_length(entry)
    assert cut is not None and 0 < cut < len(trace)
    refused(trace[:cut], 'truncated')
    refused(trace[:-1], 'truncated')
    refused(trace + b'\x00', 'trailing_bytes')
    assert g1_problems(dict(report, serial_hex=trace[:cut].hex()), expected) == ['serial trace: truncated']
    print('CONTROL gd-g1-missing-error: a trace cut before the error journey is refused as truncated')
    budget = report['retired'] // 2
    code, stopped = launch('--disc', str(directory / 'g1' / 'disc.gdi'), '--budget', str(budget), temporary=temporary)
    assert code == 4 and stopped['stop_name'] == 'budget' and stopped['retired'] == budget, (code, stopped)
    captured = bytes.fromhex(stopped['serial_hex'])
    assert len(captured) < len(trace) and trace.startswith(captured)
    refused(captured, 'truncated')
    print('CONTROL gd-g1-budget: a bounded guest stop yields a proper trace prefix without completion')


GD_CASES = ('marker-first', 'marker-second', 'wrong', 'missing', 'malformed', 'timed-out', 'failing', 'unsupported')


def verdict(cases):
    return (len(cases) == len(GD_CASES) and {name for name, _, _ in cases} == set(GD_CASES) and
            all(state == 'ran' and ok for _, state, ok in cases))


def parse_refuses(trace, script, reason):
    try:
        disc_image.parse_trace(trace, script)
    except disc_image.TraceError as error:
        assert error.args == (reason,), error.args
    else:
        raise AssertionError('trace parser accepted %s' % reason)


def wrong_trace_controls(report, expected):
    trace, reads = expected
    offset = 0
    checked = set()
    for entry in disc_image.SCRIPT:
        pointer, length = entry['dump']
        name = 'table of contents' if entry.get('toc') else 'status block' if pointer == disc_image.STATUS_BLOCK else None
        if name is not None and name not in checked:
            changed = bytearray(trace)
            changed[offset + 8] ^= 1
            assert trace_problems(dict(report, serial_hex=changed.hex()), expected) == [name]
            checked.add(name)
        offset += 8 + length
    assert checked == {'status block', 'table of contents'}
    altered = [dict(reads[0], lba=reads[0]['lba'] + 1), *reads[1:]]
    assert trace_problems(dict(report, reads=altered), expected) == ['sector reads']
    assert not trace_problems(dict(report), expected)
    print('CONTROL gd-wrong: a changed status, TOC or reader entry is detected by name')


def marker_controls(disc, report, expected, marker, directory, temporary):
    trace, _ = expected
    script = disc_image.SCRIPT
    cases = []

    wrong_trace_controls(report, expected)
    cases.append(('wrong', 'ran', True))

    gdi = disc.write(directory / 'no-marker-guest')
    track = gdi.parent / 'track03.bin'
    body = track.read_bytes()
    assert body.count(b'1ST_READ.BIN;1') == 1
    track.write_bytes(body.replace(b'1ST_READ.BIN;1', b'1ST_READ.BIX;1'))
    code, refused = launch('--disc', str(gdi), temporary=temporary)
    refusal(code, refused, 'boot', 'boot_file_missing')
    parse_refuses(b'', script, 'truncated')
    parse_refuses(trace[:8 + script[0]['dump'][1]], script, 'truncated')
    print('CONTROL gd-missing: the absent guest and incomplete trace are detected')
    cases.append(('missing', 'ran', True))

    parse_refuses(trace[:-1], script, 'truncated')
    parse_refuses(bytes([trace[0] ^ 1]) + trace[1:], script, 'selector_mismatch')
    parse_refuses(trace + b'\x00', script, 'trailing_bytes')
    short_marker = dict(script[-1], dump=(script[-1]['dump'][0], 15))
    parse_refuses(trace, (*script[:-1], short_marker), 'bad_marker_length')
    print('CONTROL gd-malformed: truncated, wrong-selector, trailing and short-marker traces are rejected')
    cases.append(('malformed', 'ran', True))

    budget = report['retired'] // 2
    gdi = directory / 'marker0' / 'disc.gdi'
    code, stopped = launch('--disc', str(gdi), '--budget', str(budget), temporary=temporary)
    assert code == 4 and stopped['stop_name'] == 'budget' and stopped['retired'] == budget
    captured = bytes.fromhex(stopped['serial_hex'])
    assert len(captured) < len(trace) and trace.startswith(captured)
    assert marker not in captured
    parse_refuses(captured, script, 'truncated')
    print('CONTROL gd-budget: a bounded guest stop yields a proper trace prefix without completion')
    cases.append(('timed-out', 'ran', True))

    patched = disc_image.build(disc.seed, 'c', patch='unsupported_function')
    gdi = patched.write(directory / 'unsupported-call')
    code, stopped = launch('--disc', str(gdi), temporary=temporary)
    assert code == 4 and stopped['stop_name'] == 'bios_vector' and stopped['fault_address'] == 0xFFFFFFBC
    assert stopped['pc'] == stopped['fault_address'] and stopped['opcode'] == 5 and stopped['r7'] == 5
    assert stopped['r6'] == 0 and stopped['serial_hex'] == trace[:0].hex()
    print('CONTROL gd-unsupported: the first unsupported GD call identifies its vector and function')
    cases.append(('unsupported', 'ran', True))
    return cases


def verdict_controls():
    good = [(name, 'ran', True) for name in GD_CASES]
    assert verdict(good)
    assert not verdict(good[:-1])
    assert not verdict(good[:-1] + [(GD_CASES[-1], 'skipped', True)])
    assert not verdict(good[:-1] + [(GD_CASES[-1], 'unavailable', True)])
    assert not verdict(good[:-1] + [(GD_CASES[-1], 'ran', False)])
    print('CONTROL gd-verdict: missing, skipped, unavailable and failed cases cannot pass')


def note_disassembly(directory):
    tool = shutil.which('sh-elf-objdump')
    if tool is None:
        print('NOTE GD guest disassembly unavailable')
        return
    for label, body in (('', disc_image.tracer_file(disc_image.SCRIPT)[:2 * len(disc_image.TRACER_CODE)]),
                        (' G1', disc_image.g1_file(disc_image.G1_SCRIPT)[:2 * len(disc_image.G1_CODE)])):
        image = directory / 'gd-guest-code.bin'
        image.write_bytes(body)
        try:
            done = subprocess.run([tool, '-D', '-b', 'binary', '-m', 'sh4', '-EL', str(image)],
                                  capture_output=True, text=True, timeout=5)
        except (OSError, subprocess.TimeoutExpired):
            print('NOTE GD%s guest disassembly unavailable' % label)
            continue
        words = re.findall(r'^\s*[0-9a-f]+:\s+([0-9a-f]{2})\s+([0-9a-f]{2})\s', done.stdout, re.M)
        observed = bytes.fromhex(''.join(lo + hi for lo, hi in words))
        result = 'matched the generated words' if done.returncode == 0 and observed == body else 'could not confirm words'
        print('NOTE GD%s guest disassembly %s' % (label, result))


assert set(REASONS) == set(disc_image.FAULTS)
seed = secrets.randbits(32)
try:
    with tempfile.TemporaryDirectory(prefix='dreamblast-disc-') as temporary:
        root_dir = Path(temporary)
        markers = []
        for index, (variant, offset) in enumerate((('a', 0), ('a', 1), ('b', 2))):
            disc = disc_image.build(seed ^ offset, variant)
            gdi = disc.write(root_dir / ('good%d' % index))
            code, report = launch('--disc', str(gdi), temporary=temporary)
            assert code == 0 and report['status'] == 'returned' and report['stop'] == 8, (code, report)
            assert report['serial_hex'] == disc.marker.hex(), report
            markers.append(report['serial_hex'])
            if index == 0:
                first_disc, first_gdi, first_dir, first_report = disc, gdi, root_dir / 'good0', report
        assert len(set(markers)) == 3, markers
        print('CONTROL distinct-markers: three discs gave three different 16-byte markers')
        code, report = launch('--disc', str(first_gdi), '--budget', '4', temporary=temporary)
        assert code == 4 and report['status'] == 'guest-stop' and report['stop'] == 0, (code, report)
        assert report['retired'] == 4 and report['serial_hex'] == '', report
        print('CONTROL budget-exhausted: exit 4 and no accepted marker')
        for name in disc_image.FAULTS:
            gdi = disc_image.build(seed, disc_image.FAULTS[name], name).write(root_dir / ('fault-' + name))
            code, report = launch('--disc', str(gdi), temporary=temporary)
            refusal(code, report, 'open' if name == 'missing_file' else 'boot', REASONS[name])
            print('CONTROL fault-%s: refused as %s and no marker' % (name.replace('_', '-'), REASONS[name]))
        # The boot name is valid but the root directory names no such file.
        renamed = disc_image.build(seed, 'a')
        gdi = renamed.write(root_dir / 'renamed')
        directory_track = root_dir / 'renamed' / 'track03.bin'
        body = directory_track.read_bytes()
        assert body.count(b'1ST_READ.BIN;1') == 1
        directory_track.write_bytes(body.replace(b'1ST_READ.BIN;1', b'1ST_READ.BIX;1'))
        code, report = launch('--disc', str(gdi), temporary=temporary)
        refusal(code, report, 'boot', 'boot_file_missing')
        print('CONTROL fault-boot-file-missing: refused as boot_file_missing and no marker')
        code, report = launch('--disc', str(root_dir / 'absent.gdi'), temporary=temporary)
        refusal(code, report, 'open', 'gdi_unreadable')
        print('CONTROL missing-disc: refused at open, reason gdi_unreadable, no path echoed')
        # GDI quirk corpus: generated at test time, never committed; outcomes are stated in the oracle suite table.
        deep = root_dir / 'deep'
        for level in range(30):
            deep = deep / ('d%02d' % level + 'x' * 21)
        assert 700 < len(str(deep.relative_to(root_dir))) < 800
        gdi = disc_image.build(seed, 'a').write(deep)
        code, report = launch('--disc', str(gdi), temporary=temporary)
        assert code == 0 and report['status'] == 'returned' and report['serial_hex'] == first_disc.marker.hex(), (code, report)
        print('CONTROL quirk-deep-directory: a disc 30 directories deep (about 750 characters of path) returned its marker')
        long_text = str(root_dir)
        while len(long_text) + 101 < 4100:
            long_text += '/' + 'p' * 100
        long_text += '/' + 'q' * (4099 - len(long_text))
        assert len(long_text) == 4100 and all(len(part) <= 255 for part in long_text.split('/'))
        long_path = Path(long_text)
        assert not os.path.lexists(long_path)
        code, report = launch('--disc', str(long_path), temporary=temporary)
        refusal(code, report, 'open', 'gdi_unreadable')
        print('CONTROL quirk-long-path: a 4,100-character --disc path is refused at open as gdi_unreadable, no path echoed')
        long_name = 'b' * 251 + '.bin'
        assert len(long_name) == 255
        gdi = disc_image.build(seed, 'a').write(root_dir / 'name255')
        text = gdi.read_text()
        assert text.count('track05.bin') == 1
        gdi.write_text(text.replace('track05.bin', long_name))
        (root_dir / 'name255' / 'track05.bin').rename(root_dir / 'name255' / long_name)
        code, report = launch('--disc', str(gdi), temporary=temporary)
        assert code == 0 and report['status'] == 'returned' and report['serial_hex'] == first_disc.marker.hex(), (code, report)
        print('CONTROL quirk-name-255-boot: a boot track with a 255-character name returned its marker')
        for label, arguments in (('unknown-flag', ('--bogus', 'x')),
                                 ('repeated-flag', ('--disc', str(first_gdi), '--disc', str(first_gdi))),
                                 ('zero-budget', ('--disc', str(first_gdi), '--budget', '0'))):
            code, report = launch(*arguments, temporary=temporary)
            assert code == 3 and report['status'] == 'refused' and report['stage'] == 'arguments', (code, report)
            assert report['reason'] == 'arguments', report
            assert 'serial_hex' not in report, report
            print('CONTROL %s: refused at the arguments stage' % label)
        # A flipped byte in the nonce of the boot file changes the marker, and the comparison notices.
        track = first_dir / 'track05.bin'
        data = bytearray(track.read_bytes())
        data[16 + disc_image.NONCE_OFFSET] ^= 0x01
        track.write_bytes(bytes(data))
        code, report = launch('--disc', str(first_gdi), temporary=temporary)
        assert code == 0 and report['status'] == 'returned', (code, report)
        assert report['serial_hex'] != first_disc.marker.hex() and report['serial_hex'] != markers[0], report
        print('CONTROL flipped-nonce-byte: the reported marker changed and no longer matches the generator')
        # Plain images of the first disc: same sectors, an explicit base, the same marker.
        iso = first_disc.image_view(45000, False).write(root_dir / 'iso')
        raw = first_disc.image_view(45000, True).write(root_dir / 'raw')
        for flag, path in (('--iso', iso), ('--raw', raw)):
            code, report = launch(flag, str(path), '--base-lba', '45000', temporary=temporary)
            assert code == 0 and report['status'] == 'returned', (flag, code, report)
            assert report['serial_hex'] == first_disc.marker.hex() == first_report['serial_hex'], report
            assert report['retired'] == first_report['retired'], (report, first_report)
        print('CONTROL image-same-marker: an iso and a raw image at base 45000 gave the gdi marker and retired count')
        leading = first_disc.image_view(44900, False).write(root_dir / 'lead')
        code, report = launch('--iso', str(leading), '--base-lba', '44900', temporary=temporary)
        assert code == 0 and report['serial_hex'] == first_disc.marker.hex(), (code, report)
        code, report = launch('--iso', str(iso), '--base-lba', '45001', temporary=temporary)
        refusal(code, report, 'boot', 'no_boot_sector')
        code, report = launch('--iso', str(iso), '--base-lba', '045000', temporary=temporary)
        assert code == 0 and report['serial_hex'] == first_disc.marker.hex(), (code, report)
        print('CONTROL image-base-rules: base 44900 booted, base 45001 refused as no_boot_sector, a leading zero is decimal')
        code, report = launch('--iso', str(iso), temporary=temporary)
        refusal(code, report, 'arguments', 'base_lba_missing')
        print('CONTROL image-base-required: an image without a base is refused as base_lba_missing')
        for arguments in (('--iso', str(iso), '--disc', str(first_gdi), '--base-lba', '45000'),
                          ('--base-lba', '45000', '--disc', str(first_gdi)),
                          ('--iso', str(iso), '--base-lba', '0x10'),
                          ('--base-lba', '45000', '--bogus', 'x')):
            code, report = launch(*arguments, temporary=temporary)
            refusal(code, report, 'arguments', 'arguments')
        print('CONTROL image-grammar: a hexadecimal base, mixed sources and an unknown flag are refused as arguments')
        code, report = launch('--iso', str(iso), '--budget', '0', temporary=temporary)
        refusal(code, report, 'arguments', 'arguments')
        print('CONTROL image-argument-precedence: a bad earlier flag wins over the missing base')
        short = root_dir / 'short.bin'
        short.write_bytes(raw.read_bytes()[:-1])
        code, report = launch('--raw', str(short), '--base-lba', '45000', temporary=temporary)
        refusal(code, report, 'open', 'track_file_size')
        print('CONTROL image-short-raw: a raw file one byte short is refused as track_file_size at open')
        planted = bytearray(iso.read_bytes())
        planted[(45200 - 45000) * 2048 + disc_image.NONCE_OFFSET] ^= 0x01
        changed = root_dir / 'planted.iso'
        changed.write_bytes(bytes(planted))
        code, report = launch('--iso', str(changed), '--base-lba', '45000', temporary=temporary)
        assert code == 0 and report['serial_hex'] != first_disc.marker.hex(), (code, report)
        print('CONTROL image-flipped-nonce: a changed image byte changed the marker')
        # The reason matrix: one launch of the driver opens (and boots) every generated case.
        pristine = first_disc.write(root_dir / 'pristine').parent
        cases = []

        def folder(name):
            target = root_dir / ('m-' + name)
            shutil.copytree(pristine, target)
            return target

        def add(name, reason, stage, edit=None, spec=None):
            target = folder(name)
            if edit is not None:
                edit(target)
            cases.append((name, spec % target if spec else 'gdi:%s/disc.gdi' % target, stage, reason))

        def patch(path, offset, value):
            data = bytearray(path.read_bytes())
            data[offset:offset + len(value)] = value
            path.write_bytes(bytes(data))

        def gdi(change):
            def edit(target):
                path = target / 'disc.gdi'
                lines = path.read_text().split('\n')
                change(lines)
                path.write_text('\n'.join(lines))
            return edit

        def field(lines, number, index, value):
            parts = lines[number].split(' ')
            parts[index] = value
            lines[number] = ' '.join(parts)

        def record_at(target):
            data = (target / 'track03.bin').read_bytes()
            assert data.count(b'1ST_READ.BIN;1') == 1
            return data.find(b'1ST_READ.BIN;1') - 33

        def on_record(offset, value):
            return lambda target: patch(target / 'track03.bin', record_at(target) + offset, value)

        def on_track03(offset, value):
            return lambda target: patch(target / 'track03.bin', offset, value)

        def le(value):
            return value.to_bytes(4, 'little')

        def unlink(name):
            return lambda target: (target / name).unlink()

        def write(name, body):
            return lambda target: (target / name).write_bytes(body)

        def not_a_file(target):
            (target / 'track01.bin').unlink()
            (target / 'track01.bin').mkdir()

        def shorten(target):
            path = target / 'track05.bin'
            path.write_bytes(path.read_bytes()[:-1])

        def far_track(target):
            gdi(lambda lines: field(lines, 5, 1, '549300'))(target)
            (target / 'track05.bin').write_bytes(bytes(2352))

        def lone_sector(target):
            (target / 'disc.gdi').write_text('1\n1 0 4 2048 t.bin 0\n')
            (target / 't.bin').write_bytes(bytes(2048))

        def long_gdi(target):
            (target / 'disc.gdi').write_bytes(b'#' * 65537)

        pvd = 16 * 2048
        add('absent-gdi', 'gdi_unreadable', 'open', unlink('disc.gdi'))
        cases.append(('trailing-slash', 'gdi:%s/' % (root_dir / 'm-absent-gdi'), 'open', 'gdi_unreadable'))
        add('gdi-too-large', 'gdi_too_large', 'open', long_gdi)
        add('gdi-first-line', 'gdi_syntax', 'open', gdi(lambda l: l.__setitem__(0, 'x')))
        add('gdi-nul', 'gdi_syntax', 'open', gdi(lambda l: l.__setitem__(0, '5\x00')))
        add('gdi-seventh-field', 'gdi_syntax', 'open', gdi(lambda l: l.__setitem__(1, l[1] + ' 7')))
        add('count-zero', 'track_count', 'open', gdi(lambda l: l.__setitem__(0, '0')))
        add('count-100', 'track_count', 'open', gdi(lambda l: l.__setitem__(0, '100')))
        add('renumbered', 'track_number', 'open', gdi(lambda l: field(l, 3, 0, '9')))
        add('type-1', 'track_type', 'open', gdi(lambda l: field(l, 1, 2, '1')))
        add('size-1024', 'sector_size', 'open', gdi(lambda l: field(l, 1, 3, '1024')))
        add('audio-2048', 'sector_size', 'open', gdi(lambda l: field(l, 2, 3, '2048')))
        add('name-parent', 'file_name', 'open', gdi(lambda l: field(l, 1, 4, '../x')))
        add('offset', 'file_offset', 'open', gdi(lambda l: field(l, 1, 5, '2048')))
        add('overlap-parser', 'track_overlap', 'open', gdi(lambda l: field(l, 2, 1, '0')))
        add('overlap-table', 'track_overlap', 'open', gdi(lambda l: field(l, 4, 1, '45030')))
        add('track-absent', 'track_file_unreadable', 'open', unlink('track05.bin'))
        add('track-directory', 'track_file_not_regular', 'open', not_a_file)
        add('track-short', 'track_file_size', 'open', shorten)
        add('track-empty', 'track_file_size', 'open', write('track05.bin', b''))
        add('range-open', 'disc_range', 'open', far_track)
        add('range-root', 'disc_range', 'boot', on_track03(pvd + 158, le(0xFFFFFF)))
        add('range-file', 'disc_range', 'boot', on_record(2, le(0xFFFFFF)))
        add('range-size', 'disc_range', 'boot', on_record(10, le(0xFFFFFFFF)))
        add('lone-sector', 'no_boot_sector', 'boot', lone_sector)
        add('hardware-id', 'bad_hardware_id', 'boot', on_track03(15, b'X'))
        add('name-slash', 'bad_boot_name', 'boot', on_track03(0x61, b'/'))
        add('name-blank', 'bad_boot_name', 'boot', on_track03(0x60, b' ' * 16))
        add('descriptor-id', 'bad_volume_descriptor', 'boot', on_track03(pvd + 1, b'CD002'))
        add('descriptor-root-size', 'bad_volume_descriptor', 'boot', on_track03(pvd + 166, le(0)))
        add('record-length', 'bad_directory', 'boot', on_record(0, bytes([16])))
        add('multi-extent', 'unsupported_record', 'boot', on_record(25, bytes([0x80])))
        add('unit-size', 'unsupported_record', 'boot', on_record(26, bytes([1])))
        add('renamed', 'boot_file_missing', 'boot', on_record(33 + 11, b'X'))
        add('size-zero', 'boot_file_empty', 'boot', on_record(10, le(0)))
        add('size-large', 'boot_file_too_large', 'boot', on_record(10, le(disc_image.LARGE_FILE_BYTES)))
        add('extent-past-tracks', 'sector_read', 'boot', on_record(2, le(100000)))
        add('mode-byte', 'sector_read', 'boot',
            lambda target: patch(target / 'track05.bin', 2352 + 15, bytes([2])))
        # Plain images of the first disc.
        one = root_dir / 'one.iso'
        one.write_bytes(bytes(2048))
        empty = root_dir / 'empty.iso'
        empty.write_bytes(b'')
        link = root_dir / 'link.iso'
        link.symlink_to(iso)
        folder_image = root_dir / 'folder.iso'
        folder_image.mkdir()
        mode2 = root_dir / 'mode2.raw'
        mode2.write_bytes(raw.read_bytes())
        patch(mode2, (45201 - 45000) * 2352 + 15, bytes([2]))
        for name, spec, stage, reason in (
                ('iso-45000', 'iso:%s:45000' % iso, 'boot', 'ok'),
                ('raw-45000', 'raw:%s:45000' % raw, 'boot', 'ok'),
                ('iso-44900', 'iso:%s:44900' % leading, 'boot', 'ok'),
                ('iso-link', 'iso:%s:45000' % link, 'boot', 'ok'),
                ('iso-absent', 'iso:%s:45000' % (root_dir / 'absent.iso'), 'open', 'track_file_unreadable'),
                ('iso-directory', 'iso:%s:45000' % folder_image, 'open', 'track_file_not_regular'),
                ('raw-short', 'raw:%s:45000' % short, 'open', 'track_file_size'),
                ('iso-empty', 'iso:%s:45000' % empty, 'open', 'track_file_size'),
                ('iso-base-max', 'iso:%s:549300' % one, 'open', 'disc_range'),
                ('iso-base-wide', 'iso:%s:4294967295' % one, 'open', 'disc_range'),
                ('iso-base-45001', 'iso:%s:45001' % iso, 'boot', 'no_boot_sector'),
                ('raw-mode-2', 'raw:%s:45000' % mode2, 'boot', 'sector_read')):
            cases.append((name, spec, stage, reason))
        base_count = len(cases)
        # PRECEDENCE: two faults on one disc; the first failing check in the documented order is the only reason
        # reported. Each row has the edit that applies both faults, the second fault's own reason when alone, and the
        # stages. A spec of None builds a generated folder; a pair of specs names plain images.
        def both(*edits):
            def edit(target):
                for one in edits:
                    one(target)
            return edit

        def short_track01(target):
            path = target / 'track01.bin'
            path.write_bytes(path.read_bytes()[:-1])

        bad_type = gdi(lambda l: field(l, 1, 2, '1'))
        seventh = gdi(lambda l: l.__setitem__(1, l[1] + ' 7'))
        out_of_order = gdi(lambda l: field(l, 3, 0, '9'))
        bad_name = gdi(lambda l: field(l, 3, 4, '../x'))
        bad_hardware = on_track03(15, b'X')
        bad_boot = on_track03(0x61, b'/')
        bad_descriptor = on_track03(pvd + 1, b'CD002')
        renamed_entry = on_record(33 + 11, b'X')
        PRECEDENCE = (
            ('overlap-over-absent', 'track_overlap', 'track_file_unreadable', 'open', 'open',
             both(gdi(lambda l: field(l, 2, 1, '0')), unlink('track05.bin')), unlink('track05.bin')),
            ('absent-over-short', 'track_file_unreadable', 'track_file_size', 'open', 'open',
             both(unlink('track05.bin'), short_track01), short_track01),
            ('syntax-over-type', 'gdi_syntax', 'track_type', 'open', 'open',
             both(bad_type, seventh), bad_type),
            ('number-over-name', 'track_number', 'file_name', 'open', 'open',
             both(out_of_order, bad_name), bad_name),
            ('hardware-over-boot-name', 'bad_hardware_id', 'bad_boot_name', 'boot', 'boot',
             both(bad_hardware, bad_boot), bad_boot),
            ('descriptor-over-renamed', 'bad_volume_descriptor', 'boot_file_missing', 'boot', 'boot',
             both(bad_descriptor, renamed_entry), renamed_entry),
            ('range-over-large', 'disc_range', 'boot_file_too_large', 'boot', 'boot',
             on_record(10, le(0xFFFFFFFF)), on_record(10, le(disc_image.LARGE_FILE_BYTES))),
        )
        pairs = []
        for name, winner, loser, stage_both, stage_alone, edit_both, edit_alone in PRECEDENCE:
            assert winner != loser, name
            add('pair-' + name, winner, stage_both, edit_both)
            add('alone-' + name, loser, stage_alone, edit_alone)
            pairs.append((name, winner, loser, stage_both, stage_alone))
        # One image pair: the table is built before the boot sector is read, so a raw image one byte short at base
        # 45001 is a size refusal, not a missing boot sector.
        cases.append(('pair-short-raw-base', 'raw:%s:45001' % short, 'open', 'track_file_size'))
        cases.append(('alone-short-raw-base', 'raw:%s:45001' % raw, 'boot', 'no_boot_sector'))
        pairs.append(('short-raw-over-base', 'track_file_size', 'no_boot_sector', 'open', 'boot'))
        assert len(pairs) == 8
        assert len({name for name, _, _, _ in cases}) == len(cases)
        matrix_launches += 1
        done = subprocess.run([str(driver)] + [spec for _, spec, _, _ in cases], capture_output=True, text=True, timeout=60)
        assert done.returncode == 0, (done.returncode, done.stderr)
        assert temporary not in done.stdout and str(driver) not in done.stdout
        lines = done.stdout.splitlines()
        assert len(lines) == len(cases), (len(lines), len(cases))
        base_lines, pair_lines = lines[:base_count], lines[base_count:]
        assert matrix_problems(base_lines, cases[:base_count]) == [], matrix_problems(base_lines, cases[:base_count])
        assert not any(line.endswith('CHANGED') for line in lines)
        tampered = list(base_lines)
        tampered[3] = tampered[3].replace('intact', 'CHANGED')
        tampered[5] = tampered[5].replace(tampered[5].split()[3], 'ok')
        assert len(matrix_problems(tampered, cases[:base_count])) == 2
        assert len(matrix_problems(base_lines[:-1], cases[:base_count])) == 1
        print('CONTROL reason-matrix: %d generated cases in one launch gave the expected stage and reason and left every refusal intact' % base_count)
        assert precedence_problems(pair_lines, pairs) == [], precedence_problems(pair_lines, pairs)
        # Planted faults: the comparison must name the pair in each.
        swapped = [(n, l, w, a, b) if n == 'number-over-name' else (n, w, l, a, b) for n, w, l, a, b in pairs]
        found = precedence_problems(pair_lines, swapped)
        assert found and all(item.startswith('number-over-name') for item in found), found
        changed = list(pair_lines)
        changed[4] = changed[4].replace('intact', 'CHANGED')
        found = precedence_problems(changed, pairs)
        assert len(found) == 1 and found[0].startswith(pairs[2][0]), found
        staged = list(pair_lines)
        staged[8] = staged[8].replace(' boot ', ' open ')
        assert staged[8] != pair_lines[8]
        found = precedence_problems(staged, pairs)
        assert len(found) == 1 and found[0].startswith(pairs[4][0]), found
        print('CONTROL precedence-pairs: %d two-fault pairs each gave the first documented reason, unlike the second fault alone' % len(pairs))
        print('CONTROL precedence-controls: a planted swap, a planted state change and a planted wrong stage are each reported by pair name')
        matrix_reasons = {reason for _, _, _, reason in cases if reason != 'ok'}
        header_text = (root / 'disc/dreamblast_disc.h').read_text()
        source_text = (root / 'disc/gdi.c').read_text()
        assert argument_seen == ARGUMENT_LEVEL, argument_seen
        assert coverage_errors(header_text, source_text, matrix_reasons, argument_seen) == []
        assert (len(matrix_reasons), len(ARGUMENT_LEVEL), len(UNIT_LEVEL)) == (24, 2, 2)
        assert not matrix_reasons & (ARGUMENT_LEVEL | UNIT_LEVEL)
        print('CONTROL reason-coverage: %d file-reachable, %d argument-level and %d unit-level reasons cover every name'
              % (len(matrix_reasons), len(ARGUMENT_LEVEL), len(UNIT_LEVEL)))
        dropped = coverage_errors(header_text, source_text, matrix_reasons - {'track_count'}, argument_seen)
        assert len(dropped) == 1 and 'track_count' in dropped[0], dropped
        swapped = source_text.replace('"gdi_syntax"', '"@"').replace('"track_count"', '"gdi_syntax"').replace('"@"', '"track_count"')
        assert coverage_errors(header_text, swapped, matrix_reasons, argument_seen), 'swapped names accepted'
        unnamed = header_text.replace('DBDISC_BASE_LBA_MISSING\n}', 'DBDISC_BASE_LBA_MISSING, DBDISC_PLANTED\n}')
        assert unnamed != header_text and coverage_errors(unnamed, source_text, matrix_reasons, argument_seen), 'unnamed enumerator accepted'
        unlaunched = coverage_errors(header_text, source_text, matrix_reasons, argument_seen - {'base_lba_missing'})
        assert len(unlaunched) == 1 and 'base_lba_missing' in unlaunched[0], unlaunched
        print('CONTROL reason-coverage-controls: a dropped reason, swapped names and an unnamed enumerator are each refused')
        cases = []
        first_marker_disc = disc_image.build(seed, 'c')
        for number, disc in enumerate((first_marker_disc, disc_image.build(seed ^ 0x80000000, 'c'))):
            observed = marker_run(disc, root_dir / ('marker%d' % number), temporary)
            cases.append((GD_CASES[number], 'ran', True))
            if number == 0:
                first_marker_run = observed
        assert first_marker_run[2] != observed[2]
        print('CONTROL gd-marker: two generated discs match the trace and reader model')
        g1_disc = disc_image.build(seed, 'd')
        g1_report, g1_expected = g1_run(g1_disc, root_dir / 'g1', temporary)
        parsed = dict(disc_image.parse_g1_trace(bytes.fromhex(g1_report['serial_hex']), disc_image.G1_SCRIPT))
        assert parsed['read_status'] == b'\x58' and parsed['read_reason'] == b'\x02'
        assert parsed['read_count_lo'] + parsed['read_count_hi'] == b'\x00\x08' and parsed['read_final'] == b'\x50'
        assert parsed['read_words'][:8] == g1_disc.user_sector(disc_image.MARKER_LBA)[:8]
        print('CONTROL gd-g1-data: the G1 packet path read one sector and the serial trace and read log equal the register model')
        g1_controls(g1_disc, g1_report, g1_expected, root_dir, temporary)
        print('CONTROL gd-layout-errors: raw, gap and audio refusals preserve guest bytes')
        cases.append(('failing', 'ran', True))
        cases.extend(marker_controls(first_marker_disc, *first_marker_run, root_dir, temporary))
        verdict_controls()
        note_disassembly(root_dir)
except AssertionError:
    print('seed=%d' % seed, file=sys.stderr)
    raise
assert launches == 41 and verdict(cases), (launches, cases)
print('PASS: disc_boot; variants=a,b,c,d faults=%d launches=%d matrix_launches=%d' % (len(REASONS), launches, matrix_launches))
